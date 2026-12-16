/**
 ******************************************************************************
 * @file           : main.c
 * @author         : Mateo Quiceno Zapata
 * @brief          : Scanning grating spectrophotometer, NUCLEO-F411RE (registers + CMSIS).
 ******************************************************************************
 * Pins, clocks and AF: docs/PINES_NUCLEO.md. Commands and data format: protocolo.md.
 * Motors: docs/MOTORES.md. Module order and tests: docs/PLAN_ESTADO.md, phase 7.
 *
 * Arquitectura: todo lo que tiene tiempo estricto va por interrupciones (pasos de los motores,
 * ITR, recepción UART, latido, SysTick). El lazo principal solo atiende comandos, el STREAM y
 * la OLED. Ninguna espera es infinita: I2C, UART y motores tienen tiempo límite y responden
 * "ERR ..." en lugar de colgarse (requisito de Taller V: no reiniciar en la presentación).
 */
#include "board.h"
#include "system.h"
#include "uart.h"
#include "i2c.h"
#include "motors.h"
#include "app.h"

int main(void)
{
    clock_init();
    systick_init();
    heartbeat_init();
    uart_init();
    i2c_init();
    car_init();
    sw_init();
    itr_init();
    app_init();

    while (1) {
        const char *line = uart_getline();
        if (line) app_command(line);
        app_poll();
    }
}
