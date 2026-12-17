/**
 * Puente ESP32 <-> Nucleo para el espectrofotómetro de barrido.
 *
 *  Nucleo USART6 (PC6 TX, PC7 RX)  <->  ESP32 UART2 (GPIO16 RX2, GPIO17 TX2), 115200 8N1.
 *  Nube: MQTT sobre TLS (puerto 8883) a un broker con usuario y contraseña (HiveMQ Cloud).
 *
 *  Tópicos (MQTT_BASE en secrets.h, por defecto "espectro"):
 *    <base>/cmd     la app publica un comando de texto ("CAR 2", "ABS", ...). El ESP32 lo
 *                   reenvía a la Nucleo terminado en "\r\n". Especiales:
 *                     STOP           detiene un SCAN (envía un byte 0x7F, que la Nucleo cuenta como tecla)
 *                     ESP INFO       estado del ESP32 (IP, red, RSSI, memoria)
 *                     ESP WIFIRESET  olvida la red Wi-Fi y reinicia en modo portal
 *                     ESP REINICIAR  reinicia el ESP32
 *    <base>/resp    cada línea que envía la Nucleo ("OK ...", "ERR ...", "D,l,S,R"), y el eco
 *                   "> comando" de lo que se reenvió.
 *    <base>/estado  retenido: "online" / "offline" (testamento MQTT).
 *
 *  Wi-Fi: si no hay red guardada o no conecta en 20 s, abre el punto de acceso "Espectro-XXXX"
 *  (clave AP_PASS) con un portal cautivo en 192.168.4.1 para elegir la red. Mantener BOOT
 *  presionado 3 s en marcha borra la red guardada y abre el portal.
 *
 *  Depuración: el USB (115200) muestra todo, y lo que escribas por el USB también va a la Nucleo.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include "mqtt_client.h"
#include "esp_crt_bundle.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Falta firmware/esp32/secrets.h: copia secrets.example.h como secrets.h y llena tus datos"
#endif

/* ------------------------------------------------------------------ pines y tiempos */

static const int PIN_RX2 = 16;              // <- PC6 (TX de USART6)
static const int PIN_TX2 = 17;              // -> PC7 (RX de USART6)
static const int PIN_BOOT = 0;              // botón BOOT de la DevKitC
static const uint32_t WIFI_TIMEOUT_MS   = 20000;
static const uint32_t PORTAL_TIMEOUT_MS = 10UL * 60UL * 1000UL;   // luego reinicia y reintenta
static const uint32_t WIFI_LOST_MS      = 3UL * 60UL * 1000UL;    // sin Wi-Fi tanto tiempo: reinicia
static const size_t   CMD_MAX = 92;         // la Nucleo acepta líneas de < 96 caracteres
static const size_t   NUC_LINE_MAX = 300;

/* ------------------------------------------------------------------ estado */

static Preferences prefs;
static WebServer   web(80);
static DNSServer   dns;
static bool        portal_mode = false;
static uint32_t    portal_t0 = 0;
static String      scan_html;               // <option> con las redes encontradas

static esp_mqtt_client_handle_t mq = nullptr;
static volatile bool mq_up = false;
static String t_cmd, t_resp, t_estado, client_id;

struct Cmd { char s[CMD_MAX + 1]; };
static QueueHandle_t cmd_q;

static char   l2[NUC_LINE_MAX + 1];  static size_t n2 = 0;   // línea desde la Nucleo
static char   lu[CMD_MAX + 1];   static size_t nu = 0;   // línea desde el USB

/* ------------------------------------------------------------------ utilidades */

static String chip_suffix()
{
    uint64_t mac = ESP.getEfuseMac();
    char b[7];
    snprintf(b, sizeof b, "%02X%02X%02X", (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
    return String(b);
}

static void publish(const String &topic, const char *msg, bool retain = false)
{
    if (mq && mq_up) esp_mqtt_client_publish(mq, topic.c_str(), msg, 0, 0, retain ? 1 : 0);
}

static void resp(const char *line)
{
    Serial.println(line);
    publish(t_resp, line);
}

static String html_escape(const String &s)
{
    String o;
    for (char c : s) {
        if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '&') o += "&amp;";
        else if (c == '"') o += "&quot;"; else o += c;
    }
    return o;
}

/* ------------------------------------------------------------------ comandos */

static void send_to_nucleo(const char *c)
{
    Serial2.print(c);
    Serial2.print("\r\n");
}

static void handle_cmd(char *c)
{
    // recortar y dejar solo ASCII imprimible
    size_t n = 0;
    for (char *p = c; *p; p++) if ((uint8_t)*p >= 0x20 && (uint8_t)*p < 0x7F) c[n++] = *p;
    c[n] = 0;
    while (n && c[n - 1] == ' ') c[--n] = 0;
    char *s = c; while (*s == ' ') s++;
    if (!*s) return;

    char echo[CMD_MAX + 4];
    snprintf(echo, sizeof echo, "> %s", s);
    resp(echo);

    if (!strcasecmp(s, "STOP")) { Serial2.write((uint8_t)0x7F); return; }
    if (!strncasecmp(s, "ESP", 3) && (s[3] == ' ' || s[3] == 0)) {
        const char *a = s[3] ? s + 4 : "";
        char b[200];
        if (!strcasecmp(a, "WIFIRESET")) {
            resp("OK ESP WIFIRESET: reinicio en modo portal de Wi-Fi");
            delay(300);
            prefs.remove("ssid"); prefs.remove("pass");
            ESP.restart();
        } else if (!strcasecmp(a, "REINICIAR")) {
            resp("OK ESP REINICIAR");
            delay(300);
            ESP.restart();
        } else {
            snprintf(b, sizeof b, "OK ESP ip=%s red=%s rssi=%d uptime=%lus heap=%u id=%s",
                     WiFi.localIP().toString().c_str(), WiFi.SSID().c_str(), (int)WiFi.RSSI(),
                     (unsigned long)(millis() / 1000UL), (unsigned)ESP.getFreeHeap(), client_id.c_str());
            resp(b);
        }
        return;
    }
    send_to_nucleo(s);
}

/* ------------------------------------------------------------------ MQTT */

static void mqtt_event(void *, esp_event_base_t, int32_t id, void *data)
{
    esp_mqtt_event_handle_t e = (esp_mqtt_event_handle_t)data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        mq_up = true;
        esp_mqtt_client_subscribe(mq, t_cmd.c_str(), 0);
        esp_mqtt_client_publish(mq, t_estado.c_str(), "online", 0, 1, 1);
        Serial.println("[mqtt] conectado");
        break;
    case MQTT_EVENT_DISCONNECTED:
        mq_up = false;
        Serial.println("[mqtt] desconectado");
        break;
    case MQTT_EVENT_DATA:
        // un comando cabe en un solo fragmento; ignorar lo demás
        if (e->current_data_offset == 0 && e->total_data_len == e->data_len && e->data_len > 0) {
            Cmd c;
            size_t n = (size_t)e->data_len < CMD_MAX ? (size_t)e->data_len : CMD_MAX;
            memcpy(c.s, e->data, n); c.s[n] = 0;
            xQueueSend(cmd_q, &c, 0);
        }
        break;
    case MQTT_EVENT_ERROR:
        if (e->error_handle && e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED)
            Serial.printf("[mqtt] rechazado (codigo %d): revisa usuario/clave en secrets.h\n", e->error_handle->connect_return_code);
        else
            Serial.println("[mqtt] error de conexion (TLS/red)");
        break;
    default: break;
    }
}

static void mqtt_start()
{
    static String uri = String("mqtts://") + MQTT_HOST + ":" + String(MQTT_PORT);
    esp_mqtt_client_config_t cfg = {};
    cfg.broker.address.uri = uri.c_str();
    cfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;   // valida el certificado del broker
    cfg.credentials.username = MQTT_USER;
    cfg.credentials.authentication.password = MQTT_PASS;
    cfg.credentials.client_id = client_id.c_str();
    cfg.session.last_will.topic = t_estado.c_str();
    cfg.session.last_will.msg = "offline";
    cfg.session.last_will.qos = 1;
    cfg.session.last_will.retain = 1;
    cfg.session.keepalive = 30;
    cfg.network.reconnect_timeout_ms = 5000;
    cfg.buffer.size = 1024;
    mq = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(mq, MQTT_EVENT_ANY, mqtt_event, nullptr);
    esp_mqtt_client_start(mq);
}

/* ------------------------------------------------------------------ portal cautivo */

static void portal_scan()
{
    int n = WiFi.scanNetworks();
    scan_html = "";
    for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (!s.length() || scan_html.indexOf("value=\"" + html_escape(s) + "\"") >= 0) continue;
        scan_html += "<option value=\"" + html_escape(s) + "\">" + html_escape(s) + " (" + String(WiFi.RSSI(i)) + " dBm" +
                     (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? ", abierta" : "") + ")</option>";
    }
    WiFi.scanDelete();
}

static const char PAGE_HEAD[] PROGMEM =
    "<!doctype html><html lang=es><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'><title>Espectrofotómetro: Wi-Fi</title>"
    "<style>body{font-family:system-ui,sans-serif;max-width:420px;margin:24px auto;padding:0 16px;color:#222}"
    "label{display:block;margin-top:14px;font-weight:600}input,select{width:100%;padding:10px;font-size:16px;"
    "box-sizing:border-box;margin-top:4px}button{margin-top:18px;width:100%;padding:12px;font-size:17px;"
    "background:#1d5fa8;color:#fff;border:0;border-radius:6px}small{color:#666}</style></head><body>";

static void page_root()
{
    String saved = prefs.getString("ssid", "");
    String h = FPSTR(PAGE_HEAD);
    h += "<h2>Espectrofotómetro: red Wi-Fi</h2><p><small>Equipo " + client_id + ". Red guardada: " +
         (saved.length() ? html_escape(saved) : String("ninguna")) + "</small></p>"
         "<form method=post action=/save>"
         "<label>Red encontrada</label><select onchange=\"document.getElementById('s').value=this.value\">"
         "<option value=''>(elige o escribe abajo)</option>" + scan_html + "</select>"
         "<label>Nombre de la red (SSID)</label><input id=s name=s maxlength=32 required value=\"" + html_escape(saved) + "\">"
         "<label>Clave</label><input name=p type=password maxlength=64>"
         "<button>Guardar y conectar</button></form>"
         "<p><a href=/rescan>Buscar redes otra vez</a></p>"
         "<p><small>Usa una red WPA2 personal o el hotspot del celular (2,4 GHz). Las redes con página de inicio "
         "de sesión o con usuario (eduroam) no sirven.</small></p></body></html>";
    web.send(200, "text/html; charset=utf-8", h);
}

static void page_save()
{
    String s = web.arg("s"), p = web.arg("p");
    s.trim();
    if (!s.length()) { web.send(400, "text/plain", "Falta el nombre de la red"); return; }
    prefs.putString("ssid", s);
    prefs.putString("pass", p);
    String h = FPSTR(PAGE_HEAD);
    h += "<h2>Guardado</h2><p>El equipo se reinicia y se conecta a <b>" + html_escape(s) +
         "</b>. Si en 20 s no lo logra, este portal vuelve a aparecer.</p></body></html>";
    web.send(200, "text/html; charset=utf-8", h);
    delay(1500);
    ESP.restart();
}

static void portal_start()
{
    portal_mode = true;
    portal_t0 = millis();
    String ap = "Espectro-" + chip_suffix().substring(2);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(ap.c_str(), AP_PASS);
    delay(200);
    portal_scan();
    dns.start(53, "*", WiFi.softAPIP());
    web.on("/", page_root);
    web.on("/save", HTTP_POST, page_save);
    web.on("/rescan", []() { portal_scan(); web.sendHeader("Location", "/"); web.send(302, "text/plain", ""); });
    web.onNotFound([]() {   // detección de portal cautivo de Android/iOS/Windows
        web.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
        web.send(302, "text/plain", "");
    });
    web.begin();
    Serial.printf("[wifi] portal abierto: red %s, clave %s, http://%s/\n", ap.c_str(), AP_PASS,
                  WiFi.softAPIP().toString().c_str());
}

static bool wifi_connect()
{
    String s = prefs.getString("ssid", ""), p = prefs.getString("pass", "");
    if (!s.length()) { Serial.println("[wifi] sin red guardada"); return false; }
    Serial.printf("[wifi] conectando a %s", s.c_str());
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(("espectro-" + chip_suffix()).c_str());
    WiFi.setAutoReconnect(true);
    WiFi.begin(s.c_str(), p.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) { delay(250); Serial.print('.'); }
    Serial.println();
    if (WiFi.status() != WL_CONNECTED) { Serial.println("[wifi] no conecto"); return false; }
    Serial.printf("[wifi] conectado, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    return true;
}

/* ------------------------------------------------------------------ arranque y lazo */

void setup()
{
    Serial.begin(115200);
    Serial2.setRxBufferSize(2048);
    Serial2.begin(115200, SERIAL_8N1, PIN_RX2, PIN_TX2);
    pinMode(PIN_BOOT, INPUT_PULLUP);
    delay(200);
    Serial.println("\n== Puente ESP32 del espectrofotometro ==");

    prefs.begin("wifi", false);
    cmd_q = xQueueCreate(8, sizeof(Cmd));
    client_id = "espectro-" + chip_suffix();
    t_cmd = String(MQTT_BASE) + "/cmd";
    t_resp = String(MQTT_BASE) + "/resp";
    t_estado = String(MQTT_BASE) + "/estado";

    if (wifi_connect()) mqtt_start();
    else portal_start();
}

static void poll_boot_button()
{
    static uint32_t t_down = 0;
    if (digitalRead(PIN_BOOT) == LOW) {
        if (!t_down) t_down = millis();
        else if (millis() - t_down > 3000) {
            Serial.println("[wifi] BOOT 3 s: borro la red y abro el portal");
            prefs.remove("ssid"); prefs.remove("pass");
            delay(100);
            ESP.restart();
        }
    } else t_down = 0;
}

void loop()
{
    poll_boot_button();

    // Nucleo -> MQTT (y USB)
    while (Serial2.available()) {
        char c = (char)Serial2.read();
        if (c == '\r') continue;
        if (c == '\n' || n2 >= NUC_LINE_MAX) {
            l2[n2] = 0;
            if (n2) resp(l2);
            n2 = 0;
            if (c == '\n') continue;
        }
        l2[n2++] = c;
    }

    // USB -> Nucleo (depuración)
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\r' || c == '\n') { lu[nu] = 0; if (nu) handle_cmd(lu); nu = 0; }
        else if (nu < CMD_MAX) lu[nu++] = c;
    }

    // MQTT -> Nucleo
    Cmd c;
    while (xQueueReceive(cmd_q, &c, 0) == pdTRUE) handle_cmd(c.s);

    if (portal_mode) {
        dns.processNextRequest();
        web.handleClient();
        if (millis() - portal_t0 > PORTAL_TIMEOUT_MS && prefs.getString("ssid", "").length()) ESP.restart();
    } else {
        static uint32_t t_lost = 0;
        if (WiFi.status() != WL_CONNECTED) {
            if (!t_lost) t_lost = millis();
            else if (millis() - t_lost > WIFI_LOST_MS) ESP.restart();
        } else t_lost = 0;
    }
    delay(1);
}
