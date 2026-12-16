/**
 * app.h: medición, intérprete de comandos (protocolo.md) y pantalla de estado.
 */
#ifndef APP_H
#define APP_H

void app_init(void);              /* sensores, OLED y mensaje de arranque */
void app_command(const char *line);
void app_poll(void);              /* STREAM y refresco de la OLED; llamar en el lazo principal */

#endif
