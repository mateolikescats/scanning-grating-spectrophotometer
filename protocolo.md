# Protocolo y notas de firmware (STM32 + ESP32)

Movido aquí el 11-dic desde DISENO_Y_MATERIALES.md (que quedó solo con diseño, materiales y dudas). Pines y alimentación: [COMPRA_Y_MONTAJE.md](docs/COMPRA_Y_MONTAJE.md) §2.

## TSL2561: qué medir

| Tema | Qué implica |
|---|---|
| Qué medir | Las **cuentas crudas de CH0**, no los lux. La fórmula de lux es empírica y no lineal (depende de CH1/CH0) y rompería el cociente de Beer-Lambert |
| Tiempo de integración | 13,7 / 101 / 402 ms. El fondo de escala depende del tiempo: 5047, 37177 y 65535 cuentas. Una lectura cerca de esos valores está **saturada** |
| Ganancia | 1× o 16×. Empieza en 1× |
| Blanco | Ajusta la luz para que el blanco quede en ~60–80 % del fondo de escala |
| Oscuridad D | Mídela con el LED apagado: incluye la luz parásita |
| CH1 | El LED blanco casi no emite IR: CH1 debe quedar cerca de cero. Si sube, hay luz parásita |
| Direcciones | Principal 0x39 (ADDR al aire), referencia 0x29 (ADDR a GND), OLED 0x3C |

Absorbancia con referencia (doble haz):

$$ A = -\log_{10}\!\left(\frac{(S-D)/(R-D_R)}{(S_0-D)/(R_0-D_R)}\right) $$

**Pista I2C (tu tema):** en el datasheet, sección "Command Register" (cada acceso lleva un byte de comando con un bit fijo en 1), luego `CONTROL`, `TIMING` y `DATA0`/`DATA1`. En el RM0383, capítulo I2C: START → dirección → registro → repeated START → lectura de 2 bytes con NACK al último. **Pregunta:** si lees la parte baja y la alta de DATA0 en dos transacciones mientras termina una integración, ¿qué puede pasar? El datasheet tiene una nota sobre esto.

## Comandos idénticos por picocom y por Wi-Fi

- El mismo intérprete atiende **USART2** (PA2/PA3, ST-LINK → `picocom`) y **USART6** (PC6/PC7 en el conector J6 de la tarjeta, hacia el ESP32). El ESP32 solo reenvía.
- **RX con DMA circular + interrupción IDLE (tu tema):** en el RM0383, bit `IDLEIE` en `CR1`, bit `DMAR` en `CR3` y la tabla de mapeo de solicitudes de DMA1/DMA2. **Pregunta:** en modo circular, ¿cómo sabes cuántos bytes nuevos llegaron cuando salta IDLE? Pista: `NDTR`.
- TX: DMA normal y no lanzar otra transmisión hasta la bandera de transferencia completa.

| Comando | Qué hace |
|---|---|
| `HOME` | Homing de los dos ejes |
| `CAR n` | Lleva la cubeta n (1–6) al haz |
| `LAMBDA x` | Mueve el detector a x nm |
| `SCAN a b p` | Barre de a a b nm en pasos de p nm |
| `DARK` / `BLANK` | Oscuridad (LED apagado) / blanco |
| `CAL c1 c2 c3` | Mide los 3 patrones y ajusta la curva |
| `RUN` | Blanco → P1–P3 → M1–M2 |
| `STREAM on/off` | Una lectura cada ~100 ms a λ fija |
| `LED on/off`, `STATUS` | Manual y estado |

Respuestas `OK ...` / `ERR ...`; datos `D,<lambda>,<S>,<R>`. El "tiempo real" se cumple en `STREAM` (λ fija); un barrido completo tarda segundos.

## Motores

- **Carrusel (STP-42D166 con A4988):** 1,8° = 200 pasos por vuelta y 6 cubetas. Antes de programar, predice si los pasos entre cubetas salen enteros y qué haces con el resto. Pista: calcula cada posición como absoluta desde el homing, no como pasos acumulados.
- **Barrido (28BYJ-48):** ~2038 pasos/vuelta con el piñón de 12 dientes, módulo 1 → ~0,0185 mm/paso. Aproxima siempre desde el mismo lado (juego del reductor).
