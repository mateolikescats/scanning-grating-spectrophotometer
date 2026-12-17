/**
 * app.c: LED de medición, lecturas, absorbancia, longitud de onda, comandos y OLED.
 *
 * Respuestas: "OK ..." o "ERR ...". Datos: "D,<lambda_nm>,<S>,<R>" (S = CH0 del detector,
 * R = CH0 de la referencia, cuentas crudas). Comandos: escribe HELP.
 *
 * Posición del carro -> lambda (plan A, sin lente), con la rejilla a D = 110,6 mm del detector:
 *     y = D * tan(asin(N * lambda))      y = y0 + pasos * mm_por_paso
 * Absorbancia con referencia (doble haz), D = oscuridad y S0/R0 = blanco:
 *     A = -log10( ((S - D) / (R - DR)) / ((S0 - D) / (R0 - DR)) )
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "app.h"
#include "board.h"
#include "system.h"
#include "uart.h"
#include "i2c.h"
#include "tsl2561.h"
#include "oled.h"
#include "motors.h"

/* ---- Parámetros ajustables con SET (se pierden al apagar) ---- */
static float s_N    = 500.0f;              /* líneas por mm de la rejilla            */
static float s_D    = 110.6f;              /* mm, rejilla -> rendija del detector     */
static float s_y0   = 0.0f;                /* mm del carro en el origen (ITR)         */
static float s_mmps = 37.699f / 4076.0f;   /* mm por medio paso (piñón 12 dientes, m = 1) */

/* ---- Estado ---- */
static uint8_t  s_led, s_stream, s_ok_main, s_ok_ref;
static uint16_t s_S, s_S1, s_R, s_R1;          /* última lectura (CH0 y CH1) */
static float    s_dark_S, s_dark_R;
static float    s_blank_S, s_blank_R;
static uint8_t  s_have_dark, s_have_blank;
static uint8_t  s_dark_ref, s_blank_ref;       /* había referencia al medir DARK / BLANK */
static int32_t  s_A_milli = INT32_MIN;         /* última absorbancia x 1000 */
static char     s_msg[22] = "listo";
static uint32_t s_t_stream, s_t_oled, s_t_oled_retry;

/* ------------------------------------------------------------------ utilidades */

static void set_msg(const char *m)
{
    strncpy(s_msg, m, sizeof s_msg - 1u);
    s_msg[sizeof s_msg - 1u] = '\0';
}

static void led_set(int on)
{
    s_led = on ? 1u : 0u;
    if (on) gpio_set(LED_PORT, LED_PIN); else gpio_clr(LED_PORT, LED_PIN);
}

/* Tiempo para que el sensor entregue una integración completa con la luz nueva. */
static void settle(void) { delay_ms(2u * tsl_integ_ms() + 30u); }

/*
 * Lee los dos sensores. El principal es obligatorio; la referencia es opcional: si no responde,
 * R = 0 y se trabaja en haz simple (ABS usa solo S). El aviso de la referencia sale solo cuando
 * cambia de estado, para no llenar el STREAM de errores.
 */
static int read_both(void)
{
    static uint8_t ref_was_ok = 1;
    int r1 = tsl_read(TSL_MAIN, &s_S, &s_S1);
    int r2 = tsl_read(TSL_REF,  &s_R, &s_R1);
    s_ok_main = (r1 == 0); s_ok_ref = (r2 == 0);
    if (r1 == TSL_REINIT) { uart_printf("ERR sensor 0x%02X estaba apagado: reencendido, mide otra vez\n", TSL_MAIN); set_msg("0x39 reencendido"); }
    else if (r1)          { uart_printf("ERR I2C 0x%02X (%d)\n", TSL_MAIN, r1); set_msg("ERR sensor 0x39"); }
    if (r2) {
        s_R = 0; s_R1 = 0;
        if (ref_was_ok) {
            uart_printf("AVISO referencia 0x%02X no responde (%d): haz simple, R=0\n", TSL_REF, r2);
            set_msg("sin ref: haz simple");
        }
    } else if (!ref_was_ok) {
        uart_printf("OK referencia 0x%02X de vuelta\n", TSL_REF);
    }
    ref_was_ok = (r2 == 0);
    return r1 ? -1 : 0;
}

static int lambda_to_hs(float nm, int32_t *hs)
{
    float s = s_N * nm * 1e-6f;                 /* sen(theta) = N [1/mm] * lambda [mm] */
    if (s <= 0.0f || s >= 0.95f) return -1;
    float y = s_D * tanf(asinf(s));
    *hs = (int32_t)lroundf((y - s_y0) / s_mmps);
    return 0;
}

static int32_t current_nm(void)
{
    if (!sw_homed()) return -1;
    float y = s_y0 + (float)sw_pos() * s_mmps;
    return (int32_t)lroundf(sinf(atanf(y / s_D)) / (s_N * 1e-6f));
}

/* Imprime un float con 3 decimales sin printf de float. */
static void fmt3(char *b, size_t n, float v)
{
    long m = lroundf(v * 1000.0f);
    snprintf(b, n, "%s%ld.%03ld", m < 0 ? "-" : "", labs(m) / 1000, labs(m) % 1000);
}

static void print_data(void)
{
    uart_printf("D,%ld,%u,%u\n", (long)current_nm(), s_S, s_R);
}

/* ------------------------------------------------------------------ OLED */

static void oled_status(void)
{
    char l[24], a[12];
    int32_t nm = current_nm();
    int cv = car_cuvette();

    oled_line(0, "Espectrofotometro");
    if (nm >= 0) snprintf(l, sizeof l, "L=%ldnm", (long)nm); else snprintf(l, sizeof l, "L=--");
    if (cv)      snprintf(l + strlen(l), sizeof l - strlen(l), "  cubeta %d", cv);
    else         snprintf(l + strlen(l), sizeof l - strlen(l), "  cubeta -");
    oled_line(1, l);
    snprintf(l, sizeof l, "S=%u R=%u", s_S, s_R);                oled_line(2, l);
    if (s_A_milli != INT32_MIN) { fmt3(a, sizeof a, (float)s_A_milli / 1000.0f); snprintf(l, sizeof l, "A=%s", a); }
    else snprintf(l, sizeof l, "A=--");
    oled_line(3, l);
    snprintf(l, sizeof l, "LED:%s STREAM:%s", s_led ? "on" : "off", s_stream ? "on" : "off"); oled_line(4, l);
    snprintf(l, sizeof l, "Home C:%s S:%s", car_homed() ? "ok" : "--", sw_homed() ? "ok" : "--"); oled_line(5, l);
    snprintf(l, sizeof l, "ITR C:%d S:%d", itr_car(), itr_sw()); oled_line(6, l);
    oled_line(7, s_msg);
}

/* ------------------------------------------------------------------ medición */

static void cmd_dark(void)
{
    uint8_t was = s_led;
    led_set(0); settle();
    if (read_both() == 0) {
        s_dark_S = s_S; s_dark_R = s_R; s_have_dark = 1; s_dark_ref = s_ok_ref;
        uart_printf("OK DARK S=%u R=%u\n", s_S, s_R);
        set_msg("oscuridad ok");
    }
    led_set(was);
}

static void cmd_blank(void)
{
    led_set(1); settle();
    if (read_both() == 0) {
        s_blank_S = s_S; s_blank_R = s_R; s_have_blank = 1; s_blank_ref = s_ok_ref;
        uart_printf("OK BLANK S=%u R=%u%s\n", s_S, s_R, (s_S >= tsl_full_scale()) ? " SAT" : "");
        set_msg("blanco ok");
    }
}

static void cmd_abs(void)
{
    char a[12];
    if (!s_have_dark || !s_have_blank) { uart_write("ERR falta DARK o BLANK\n"); return; }
    if (!s_led) { led_set(1); settle(); }
    if (read_both()) return;
    /* Doble haz solo si hubo referencia en DARK, BLANK y ahora; si no, haz simple (solo S). */
    int dual = s_ok_ref && s_dark_ref && s_blank_ref;
    float s  = (float)s_S - s_dark_S,       r  = (float)s_R - s_dark_R;
    float s0 = s_blank_S - s_dark_S,        r0 = s_blank_R - s_dark_R;
    if (s <= 0.0f || s0 <= 0.0f || (dual && (r <= 0.0f || r0 <= 0.0f))) { uart_write("ERR senal <= oscuridad (el LED no llega al sensor)\n"); return; }
    float A = dual ? -log10f((s / r) / (s0 / r0)) : -log10f(s / s0);
    s_A_milli = lroundf(A * 1000.0f);
    fmt3(a, sizeof a, A);
    uart_printf("OK A=%s S=%u R=%u%s\n", a, s_S, s_R, dual ? "" : " SIMPLE");
    set_msg("absorbancia ok");
}

static void cmd_scan(float a, float b, float p)
{
    if (!sw_homed()) { uart_write("ERR barrido sin HOME\n"); return; }
    if (p <= 0.0f || b < a) { uart_write("ERR SCAN a b p con a <= b y p > 0\n"); return; }
    led_set(1);
    uart_write("OK SCAN inicio (cualquier tecla lo detiene)\n");
    set_msg("barriendo...");
    for (float nm = a; nm <= b + 0.01f; nm += p) {
        int32_t hs;
        if (lambda_to_hs(nm, &hs) || hs < 0 || hs > SW_MAX_HS) { uart_printf("ERR %ld nm fuera de rango\n", (long)lroundf(nm)); break; }
        if (sw_goto(hs)) { uart_write("ERR motor de barrido\n"); break; }
        settle();
        if (read_both()) break;
        uart_printf("D,%ld,%u,%u\n", (long)lroundf(nm), s_S, s_R);
        oled_status();
        if (uart_abort_requested()) { uart_write("OK SCAN detenido\n"); set_msg("scan detenido"); return; }
    }
    sw_release();
    uart_write("OK SCAN fin\n");
    set_msg("scan fin");
}

/* ------------------------------------------------------------------ comandos */

static void report_motor(const char *what, int r)
{
    switch (r) {
    case 0:  uart_printf("OK %s\n", what); set_msg("ok"); break;
    case -1: uart_printf("ERR %s: no encontro la bandera del ITR\n", what); set_msg("ERR homing"); break;
    case -3: uart_printf("ERR %s: falta HOME\n", what); set_msg("ERR falta HOME"); break;
    case -4: uart_printf("ERR %s: fuera de rango\n", what); break;
    default: uart_printf("ERR %s: tiempo agotado\n", what); set_msg("ERR motor"); break;
    }
}

static void cmd_status(void)
{
    char a[12] = "--";
    if (s_A_milli != INT32_MIN) fmt3(a, sizeof a, (float)s_A_milli / 1000.0f);
    uart_printf("OK STATUS lambda=%ld cubeta=%d led=%u stream=%u homeC=%d homeS=%d itrC=%d itrS=%d "
                "posC=%ld posS=%ld S=%u S1=%u R=%u R1=%u A=%s gain=%ux integ=%lums oled=%d\n",
                (long)current_nm(), car_cuvette(), s_led, s_stream, car_homed(), sw_homed(),
                itr_car(), itr_sw(), (long)car_pos(), (long)sw_pos(), s_S, s_S1, s_R, s_R1, a,
                tsl_gain16() ? 16u : 1u, (unsigned long)tsl_integ_ms(), oled_present());
}

static void cmd_help(void)
{
    uart_write(
        "Comandos:\n"
        "  STATUS | HELP | I2CSCAN\n"
        "  LED ON|OFF | READ | STREAM ON|OFF\n"
        "  DARK | BLANK | ABS\n"
        "  HOME [CAR|SW] | CAR n (1-6) | LAMBDA nm | SCAN a b p\n"
        "  ZERO SW (orden 0 aqui) | ZERO CAR (cubeta 1 aqui): sin ITR\n"
        "  CSTEP n (pasos carrusel) | SSTEP n (medios pasos barrido) | RELEASE\n"
        "  GAIN 1|16 | INTEG 14|101|402\n"
        "  SET MMPS x | SET Y0 mm | SET N lineas/mm | SET CAROFF pasos\n");
}

void app_command(const char *line)
{
    char buf[96], *argv[5] = { 0 };
    int argc = 0;
    strncpy(buf, line, sizeof buf - 1u); buf[sizeof buf - 1u] = '\0';
    for (char *t = strtok(buf, " \t"); t && argc < 5; t = strtok(0, " \t")) argv[argc++] = t;
    if (argc == 0) return;
    const char *c = argv[0], *a1 = argv[1] ? argv[1] : "";
#define IS(x) (strcasecmp(c, (x)) == 0)

    if (IS("HELP")) cmd_help();
    else if (IS("STATUS")) cmd_status();
    else if (IS("LED")) {
        if (!strcasecmp(a1, "ON")) led_set(1); else if (!strcasecmp(a1, "OFF")) led_set(0);
        else { uart_write("ERR LED ON|OFF\n"); return; }
        uart_printf("OK LED %s\n", s_led ? "ON" : "OFF");
    }
    else if (IS("READ")) {
        if (read_both() == 0) {
            print_data();
            uart_printf("OK CH1 S1=%u R1=%u%s\n", s_S1, s_R1, (s_S >= tsl_full_scale() || s_R >= tsl_full_scale()) ? " SAT" : "");
        }
    }
    else if (IS("STREAM")) {
        if (!strcasecmp(a1, "ON")) s_stream = 1; else if (!strcasecmp(a1, "OFF")) s_stream = 0;
        else { uart_write("ERR STREAM ON|OFF\n"); return; }
        uart_printf("OK STREAM %s\n", s_stream ? "ON" : "OFF");
    }
    else if (IS("DARK"))  cmd_dark();
    else if (IS("BLANK")) cmd_blank();
    else if (IS("ABS"))   cmd_abs();
    else if (IS("HOME")) {
        int r;
        if (!strcasecmp(a1, "CAR") || !*a1) { set_msg("homing carrusel"); oled_status(); r = car_home(); report_motor("HOME CAR", r); }
        if (!strcasecmp(a1, "SW")  || !*a1) { set_msg("homing barrido");  oled_status(); r = sw_home();  report_motor("HOME SW", r); }
    }
    else if (IS("ZERO")) {                       /* respaldo sin ITR: fija la posición actual como origen */
        if      (!strcasecmp(a1, "SW"))  { sw_set_zero();  uart_write("OK ZERO SW (orden 0 aqui)\n");  set_msg("cero barrido manual"); }
        else if (!strcasecmp(a1, "CAR")) { car_set_zero(); uart_write("OK ZERO CAR (cubeta 1 aqui)\n"); set_msg("cero carrusel manual"); }
        else uart_write("ERR ZERO SW|CAR\n");
    }
    else if (IS("CAR")) {
        int n = atoi(a1);
        report_motor("CAR", car_goto_cuvette(n));
    }
    else if (IS("LAMBDA")) {
        int32_t hs;
        float nm = strtof(a1, 0);
        if (lambda_to_hs(nm, &hs) || hs < 0 || hs > SW_MAX_HS) { uart_write("ERR LAMBDA fuera de rango\n"); return; }
        int r = sw_goto(hs);
        report_motor("LAMBDA", r);
    }
    else if (IS("SCAN")) {
        if (argc < 4) { uart_write("ERR SCAN a b p\n"); return; }
        cmd_scan(strtof(argv[1], 0), strtof(argv[2], 0), strtof(argv[3], 0));
    }
    else if (IS("CSTEP"))   report_motor("CSTEP", car_move_rel(strtol(a1, 0, 10)));
    else if (IS("SSTEP"))   { int r = sw_move_rel(strtol(a1, 0, 10)); report_motor("SSTEP", r); }
    else if (IS("RELEASE")) { car_release(); sw_release(); uart_write("OK RELEASE\n"); }
    else if (IS("GAIN")) {
        int g = atoi(a1);
        if (g != 1 && g != 16) { uart_write("ERR GAIN 1|16\n"); return; }
        if (tsl_set_timing(g == 16, (uint8_t)(tsl_integ_ms() == 14u ? 0 : tsl_integ_ms() == 101u ? 1 : 2))) { uart_write("ERR I2C\n"); return; }
        uart_printf("OK GAIN %d\n", g);
    }
    else if (IS("INTEG")) {
        int t = atoi(a1), code = (t == 14) ? 0 : (t == 101) ? 1 : (t == 402) ? 2 : -1;
        if (code < 0) { uart_write("ERR INTEG 14|101|402\n"); return; }
        if (tsl_set_timing(tsl_gain16(), (uint8_t)code)) { uart_write("ERR I2C\n"); return; }
        uart_printf("OK INTEG %d ms (saturacion %u)\n", t, tsl_full_scale());
    }
    else if (IS("SET")) {
        const char *v = argv[2] ? argv[2] : "";
        char f[16];
        if      (!strcasecmp(a1, "MMPS"))   { s_mmps = strtof(v, 0); fmt3(f, sizeof f, s_mmps * 1000.0f); uart_printf("OK MMPS %s um\n", f); }
        else if (!strcasecmp(a1, "Y0"))     { s_y0 = strtof(v, 0);   fmt3(f, sizeof f, s_y0);           uart_printf("OK Y0 %s mm\n", f); }
        else if (!strcasecmp(a1, "N"))      { s_N = strtof(v, 0);    uart_printf("OK N %ld\n", (long)lroundf(s_N)); }
        else if (!strcasecmp(a1, "CAROFF")) { g_car_offset = strtol(v, 0, 10); uart_printf("OK CAROFF %ld\n", (long)g_car_offset); }
        else uart_write("ERR SET MMPS|Y0|N|CAROFF valor\n");
    }
    else if (IS("I2CSCAN")) {
        uart_write("OK I2CSCAN:");
        for (uint8_t a = 0x08; a < 0x78; a++) if (i2c_probe(a) == 0) uart_printf(" 0x%02X", a);
        uart_write("\n");
    }
    else if (IS("I2CR")) {                       /* diagnóstico: I2CR addr cmd n (hex, hex, 1..4) */
        if (argc < 4) { uart_write("ERR I2CR addr cmd n (ej. I2CR 39 8A 1)\n"); return; }
        uint8_t ad = (uint8_t)strtol(a1, 0, 16), rg = (uint8_t)strtol(argv[2], 0, 16), d[4] = { 0 };
        int n = atoi(argv[3]); if (n < 1) n = 1; if (n > 4) n = 4;
        int r = i2c_read_reg(ad, rg, d, (uint16_t)n);
        if (r) { extern volatile uint8_t g_i2c_stage; uart_printf("ERR I2CR (%d) etapa %u\n", r, g_i2c_stage); return; }
        uart_write("OK I2CR:");
        for (int i = 0; i < n; i++) uart_printf(" %02X", d[i]);
        uart_write("\n");
    }
    else if (IS("CAL") || IS("RUN")) uart_write("ERR todavia no implementado\n");
    else uart_printf("ERR comando desconocido: %s (HELP)\n", c);
#undef IS
}

/* ------------------------------------------------------------------ arranque y lazo */

void app_init(void)
{
    uint8_t id_m = 0, id_r = 0;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    gpio_mode(LED_PORT, LED_PIN, GPIO_OUT);
    led_set(0);

    delay_ms(50);                                   /* los módulos I2C arrancan */
    int rm = tsl_init(TSL_MAIN, &id_m);
    int rr = tsl_init(TSL_REF,  &id_r);
    int ro = oled_init();

    uart_write("\n== Espectrofotometro de barrido (NUCLEO-F411RE, 100 MHz) ==\n");
    if (rm) uart_write("ERR TSL2561 principal 0x39 no responde\n"); else uart_printf("OK TSL2561 0x39 id=0x%02X\n", id_m);
    if (rr) uart_write("ERR TSL2561 referencia 0x29 no responde\n"); else uart_printf("OK TSL2561 0x29 id=0x%02X\n", id_r);
    if (ro) uart_write("ERR OLED 0x3C no responde\n");             else uart_write("OK OLED 0x3C\n");
    uart_write("Escribe HELP\n");
    set_msg((rm || rr) ? "ERR sensor (I2CSCAN)" : "listo");
    oled_status();
}

void app_poll(void)
{
    uint32_t now = millis();

    if (s_stream && (now - s_t_stream) >= 150u) {
        s_t_stream = now;
        if (read_both() == 0) print_data();
    }
    if ((now - s_t_oled) >= 300u) {
        s_t_oled = now;
        if (oled_present()) oled_status();
        else if ((now - s_t_oled_retry) >= 5000u) {   /* si la OLED se cayó, reintentar cada 5 s */
            s_t_oled_retry = now;
            if (oled_init() == 0) oled_status();
        }
    }
}
