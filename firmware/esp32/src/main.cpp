/**
 * Puente ESP32 <-> Nucleo del espectrofotómetro, con broker MQTT y la app en el propio ESP32.
 *
 *  Nucleo USART6 (PC6 TX, PC7 RX)  <->  ESP32 UART2 (GPIO16 RX2, GPIO17 TX2), 115200 8N1.
 *
 *  Red:
 *    - Punto de acceso propio "Espectro-XXXX" (clave AP_PASS), siempre activo, IP 192.168.4.1.
 *    - Opcional: además se une a una red Wi-Fi (se configura en http://192.168.4.1/wifi). En esa red
 *      se llega por su IP o por http://espectro.local.
 *  Servicios:
 *    - HTTP  :80    la app (carpeta app/ del repo, embebida al compilar) y /wifi
 *    - MQTT  :1883  broker MQTT (TCP), usuario y clave BROKER_USER / BROKER_PASS
 *    - MQTT  :81    el mismo broker por WebSocket (lo usa la app)
 *
 *  Tópicos (MQTT_BASE, por defecto "espectro"):
 *    <base>/cmd     comando de texto para la Nucleo ("CAR 2", "ABS"...). Se reenvía terminado en "\r\n".
 *                   Especiales: STOP (detiene un SCAN: envía 0x7F), ESP INFO, ESP WIFIRESET, ESP REINICIAR.
 *    <base>/resp    cada línea de la Nucleo ("OK ...", "ERR ...", "D,l,S,R") y el eco "> comando".
 *    <base>/estado  "online" cada 5 s (latido).
 *
 *  Mantener BOOT 3 s borra la red Wi-Fi guardada (el punto de acceso propio sigue).
 *  Depuración: el USB (115200) muestra todo, y lo que escribas por el USB también va a la Nucleo.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <PicoMQTT.h>
#include <PicoWebsocket.h>
#include "app_files.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Falta firmware/esp32/secrets.h: copia secrets.example.h como secrets.h y cambia las claves"
#endif

/* ------------------------------------------------------------------ pines y tamaños */

static const int PIN_RX2 = 16;              // <- PC6 (TX de USART6)
static const int PIN_TX2 = 17;              // -> PC7 (RX de USART6)
static const int PIN_BOOT = 0;              // botón BOOT de la DevKitC
static const size_t CMD_MAX = 92;           // la Nucleo acepta líneas de < 96 caracteres
static const size_t NUC_LINE_MAX = 300;

/* ------------------------------------------------------------------ broker MQTT */

class Broker : public PicoMQTT::ServerLocalSubscribe {
public:
    using PicoMQTT::ServerLocalSubscribe::ServerLocalSubscribe;
    int clients = 0;
protected:
    PicoMQTT::ConnectReturnCode auth(const char *, const char *user, const char *pass) override {
        if (user && pass && !strcmp(user, BROKER_USER) && !strcmp(pass, BROKER_PASS)) return PicoMQTT::CRC_ACCEPTED;
        return PicoMQTT::CRC_BAD_USERNAME_OR_PASSWORD;
    }
    void on_connected(const char *id) override    { clients++; Serial.printf("[mqtt] conectado %s\n", id); }
    void on_disconnected(const char *id) override { clients--; Serial.printf("[mqtt] desconectado %s\n", id); }
};

static WiFiServer tcp1883(1883);
static WiFiServer ws_tcp(81);
static PicoWebsocket::Server<::WiFiServer> ws81(ws_tcp);
static Broker mqtt(tcp1883, ws81);

/* ------------------------------------------------------------------ estado */

static Preferences prefs;
static WebServer   web(80);
static DNSServer   dns;
static String      t_cmd, t_resp, t_estado, ap_name, scan_html;

struct Cmd { char s[CMD_MAX + 1]; };
static QueueHandle_t cmd_q;
static void ap_dhcp(IPAddress dns_srv);

static char   l2[NUC_LINE_MAX + 1];  static size_t n2 = 0;   // línea desde la Nucleo
static char   lu[CMD_MAX + 1];       static size_t nu = 0;   // línea desde el USB

/* ------------------------------------------------------------------ utilidades */

static String chip_suffix()
{
    uint64_t mac = ESP.getEfuseMac();
    char b[7];
    snprintf(b, sizeof b, "%02X%02X%02X", (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
    return String(b);
}

static void resp(const char *line)
{
    Serial.println(line);
    mqtt.publish(t_resp.c_str(), line);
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

static String sta_info()
{
    if (WiFi.status() == WL_CONNECTED)
        return "red " + WiFi.SSID() + ", IP " + WiFi.localIP().toString() + ", " + String(WiFi.RSSI()) + " dBm";
    String s = prefs.getString("ssid", "");
    return s.length() ? "sin conexion a " + s : "sin red configurada";
}

/* ------------------------------------------------------------------ comandos */

static void wifi_forget()
{
    prefs.remove("ssid"); prefs.remove("pass");
    WiFi.disconnect(false, true);
}

static void handle_cmd(char *c)
{
    size_t n = 0;   // solo ASCII imprimible, sin espacios al borde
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
        if (!strcasecmp(a, "WIFIRESET")) {
            wifi_forget();
            resp("OK ESP WIFIRESET: red olvidada; la red propia sigue activa");
        } else if (!strcasecmp(a, "REINICIAR")) {
            resp("OK ESP REINICIAR");
            delay(300);
            ESP.restart();
        } else {
            char b[220];
            snprintf(b, sizeof b, "OK ESP ap=%s wifi=%s clientes=%d uptime=%lus heap=%u",
                     ap_name.c_str(), sta_info().c_str(), mqtt.clients, (unsigned long)(millis() / 1000UL),
                     (unsigned)ESP.getFreeHeap());
            resp(b);
        }
        return;
    }
    Serial2.print(s);
    Serial2.print("\r\n");
}

/* ------------------------------------------------------------------ web: app y /wifi */

static void wifi_scan()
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

static void page_wifi()
{
    if (web.hasArg("rescan") || !scan_html.length()) wifi_scan();
    String h = FPSTR(PAGE_HEAD);
    h += "<h2>Red Wi-Fi del espectrofotómetro</h2>"
         "<p>Red propia: <b>" + ap_name + "</b> (http://192.168.4.1), siempre activa.<br>Otra red: " +
         html_escape(sta_info()) + "</p>"
         "<form method=post action=/wifi>"
         "<label>Red encontrada</label><select onchange=\"document.getElementById('s').value=this.value\">"
         "<option value=''>(elige o escribe abajo)</option>" + scan_html + "</select>"
         "<label>Nombre de la red (SSID)</label><input id=s name=s maxlength=32 value=\"" +
         html_escape(prefs.getString("ssid", "")) + "\">"
         "<label>Clave</label><input name=p type=password maxlength=64>"
         "<button>Guardar y conectar</button></form>"
         "<p><a href='/wifi?rescan=1'>Buscar redes otra vez</a> · <a href='/'>Volver a la app</a></p>"
         "<form method=post action=/wifi><input type=hidden name=forget value=1>"
         "<button style='background:#888'>Olvidar la red</button></form>"
         "<p><small>Red WPA2 personal o hotspot de 2,4 GHz. Las redes con página de login o con usuario "
         "(eduroam) no sirven. En esa red la app queda en http://IP-del-ESP32 o http://espectro.local</small></p>"
         "</body></html>";
    web.send(200, "text/html; charset=utf-8", h);
}

static void page_wifi_save()
{
    String h = FPSTR(PAGE_HEAD);
    if (web.hasArg("forget")) {
        wifi_forget();
        h += "<h2>Red olvidada</h2><p>Queda solo la red propia " + ap_name + ".</p><p><a href=/wifi>Volver</a></p>";
        web.send(200, "text/html; charset=utf-8", h);
        return;
    }
    String s = web.arg("s"), p = web.arg("p");
    s.trim();
    if (!s.length()) { web.send(400, "text/plain", "Falta el nombre de la red"); return; }
    prefs.putString("ssid", s);
    prefs.putString("pass", p);
    h += "<h2>Conectando a " + html_escape(s) + "…</h2><p>Espera 15 s y abre <a href=/wifi>/wifi</a> para ver la IP "
         "que recibió. La red propia " + ap_name + " sigue activa.</p>";
    web.send(200, "text/html; charset=utf-8", h);
    delay(300);
    WiFi.disconnect(false, false);
    WiFi.begin(s.c_str(), p.c_str());
}

static void serve_app()
{
    String path = web.uri();
    if (path == "/") path = "/index.html";
    for (size_t i = 0; i < APP_FILES_N; i++) {
        if (path == APP_FILES[i].path) {
            web.sendHeader("Content-Encoding", "gzip");
            web.sendHeader("Cache-Control", "no-cache");
            web.send_P(200, APP_FILES[i].mime, (const char *)APP_FILES[i].data, APP_FILES[i].len);
            return;
        }
    }
    // detección de portal cautivo: responder "hay internet" para que el celular no abandone la red
    if (path == "/generate_204" || path == "/gen_204") { web.send(204); return; }
    if (path == "/hotspot-detect.html") { web.send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>"); return; }
    if (path == "/connecttest.txt") { web.send(200, "text/plain", "Microsoft Connect Test"); return; }
    if (path == "/ncsi.txt") { web.send(200, "text/plain", "Microsoft NCSI"); return; }
    web.sendHeader("Location", "/");
    web.send(302, "text/plain", "");
}

/* ------------------------------------------------------------------ arranque y lazo */

void setup()
{
    Serial.begin(115200);
    Serial2.setRxBufferSize(2048);
    Serial2.begin(115200, SERIAL_8N1, PIN_RX2, PIN_TX2);
    pinMode(PIN_BOOT, INPUT_PULLUP);
    delay(200);
    Serial.println("\n== Puente ESP32 del espectrofotometro (broker MQTT local) ==");

    prefs.begin("wifi", false);
    cmd_q = xQueueCreate(8, sizeof(Cmd));
    t_cmd = String(MQTT_BASE) + "/cmd";
    t_resp = String(MQTT_BASE) + "/resp";
    t_estado = String(MQTT_BASE) + "/estado";
    ap_name = "Espectro-" + chip_suffix().substring(2);

    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.setHostname("espectro");
    WiFi.softAP(ap_name.c_str(), AP_PASS);
    ap_dhcp(IPAddress(192, 168, 4, 1));
    WiFi.setAutoReconnect(true);
    String s = prefs.getString("ssid", "");
    if (s.length()) {
        Serial.printf("[wifi] conectando a %s\n", s.c_str());
        WiFi.begin(s.c_str(), prefs.getString("pass", "").c_str());
    }
    Serial.printf("[wifi] red propia %s (clave %s): http://%s/\n", ap_name.c_str(), AP_PASS,
                  WiFi.softAPIP().toString().c_str());

    dns.start(53, "*", WiFi.softAPIP());
    MDNS.begin("espectro");
    MDNS.addService("http", "tcp", 80);
    MDNS.addService("mqtt", "tcp", 1883);

    web.on("/wifi", HTTP_GET, page_wifi);
    web.on("/wifi", HTTP_POST, page_wifi_save);
    web.onNotFound(serve_app);
    web.begin();

    mqtt.subscribe(t_cmd.c_str(), [](const char *payload) {
        Cmd c;
        strncpy(c.s, payload, CMD_MAX); c.s[CMD_MAX] = 0;
        xQueueSend(cmd_q, &c, 0);
    });
    mqtt.begin();
    Serial.println("[mqtt] broker en 1883 (TCP) y 81 (WebSocket)");
}

static void poll_boot_button()
{
    static uint32_t t_down = 0;
    if (digitalRead(PIN_BOOT) == LOW) {
        if (!t_down) t_down = millis();
        else if (millis() - t_down > 3000) {
            Serial.println("[wifi] BOOT 3 s: olvido la red guardada");
            wifi_forget();
            t_down = 0;
            while (digitalRead(PIN_BOOT) == LOW) delay(10);
        }
    } else t_down = 0;
}

/* Con salida a internet (la red Wi-Fi configurada): el ESP32 enruta (NAPT) a quien esté en su red
 * propia, así el celular tiene internet y a la vez llega a 192.168.4.1. Sin salida: DNS cautivo. */
static bool dns_on = true;

static void ap_dhcp(IPAddress dns_srv)
{
    WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0),
                      IPAddress(192, 168, 4, 2), dns_srv);
}

static void poll_wifi()
{
    static bool up = false;
    bool now = WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0);
    if (now == up) return;
    up = now;
    if (up) {
        Serial.printf("[wifi] %s\n", sta_info().c_str());
        dns.stop(); dns_on = false;
        ap_dhcp(WiFi.dnsIP(0));
        bool ok = WiFi.AP.enableNAPT(true);
        Serial.printf("[wifi] internet compartido con la red %s: %s\n", ap_name.c_str(), ok ? "si" : "no");
    } else {
        Serial.println("[wifi] sin salida a internet");
        WiFi.AP.enableNAPT(false);
        ap_dhcp(IPAddress(192, 168, 4, 1));
        dns.start(53, "*", WiFi.softAPIP()); dns_on = true;
    }
}

void loop()
{
    poll_boot_button();
    poll_wifi();
    if (dns_on) dns.processNextRequest();
    web.handleClient();
    mqtt.loop();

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

    static uint32_t t_beat = 0;
    if (millis() - t_beat > 5000) { t_beat = millis(); mqtt.publish(t_estado.c_str(), "online"); }
    delay(1);
}
