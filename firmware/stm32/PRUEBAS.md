# Pruebas del firmware, en orden

Consola: `picocom -b 115200 /dev/ttyACM0` (WSL) o PuTTY/Tera Term en el COM del ST-LINK (Windows), 115200 8N1. Los comandos no distinguen mayúsculas. Respuestas `OK ...` o `ERR ...`; datos `D,<lambda>,<S>,<R>`.

Haz cada prueba y pasa a la siguiente solo si funcionó. Lo que debes ver está a la derecha.

## 1. Arranque (sin motores ni 12 V)

| Prueba | Qué debes ver |
|---|---|
| Flashear y abrir la consola; reset (botón negro) | Mensaje `== Espectrofotometro ... ==` y una línea `OK`/`ERR` por cada sensor y la OLED |
| LED de la tarjeta (PH1) | Parpadea 2,5 veces por segundo |
| Escribir `HELP` | La lista de comandos (con eco de lo que escribes) |
| `STATUS` | Una línea con todo el estado |

Si no aparece nada: revisa el COM y los 115200. Si el LED no parpadea, el latido puede estar en PH0 (PINES_NUCLEO §6).

## 2. I2C, sensores y OLED

| Prueba | Qué debes ver |
|---|---|
| `I2CSCAN` | `0x29 0x39 0x3C` |
| Arranque | `OK TSL2561 0x39 id=0x5X` y `0x29 id=0x5X` (0x5_ = TSL2561 T/FN/CL) |
| OLED | Pantalla de estado. Si sale corrida 2 px o con basura a un lado, cambia `OLED_COL_OFFSET` en `oled.c` |
| `READ`, luego tapar el sensor y `READ` otra vez | S baja al tapar el principal; R baja al tapar el de referencia |
| Desconectar SDA de un sensor y `READ` | `ERR I2C 0x39 (...)` y la máquina sigue respondiendo. Reconectar y `READ` vuelve a funcionar |

## 3. LED de medición (con los 12 V)

| Prueba | Qué debes ver |
|---|---|
| `LED ON` / `LED OFF` | El LED blanco enciende y apaga |
| `STREAM ON` | Líneas `D,...` cada ~150 ms. R sube mucho con el LED encendido. `STREAM OFF` para |
| `INTEG 14` / `101` / `402`, `GAIN 1` / `16` | Cambia la escala. Elige la que deje R y el blanco lejos de la saturación (aparece `SAT`) |
| `DARK`, `BLANK`, `ABS` | `OK A=0.000` aprox. con el mismo blanco. Con una tarjeta de color o la cubeta con tinta, A sube |

## 4. Carrusel (A4988 + STP-42D166)

Antes: Vref ajustado, motor conectado con los 12 V apagados.

| Prueba | Qué debes ver |
|---|---|
| `CSTEP 200` | Una vuelta exacta (marca en el disco). `CSTEP -200` vuelve |
| `CSTEP 33` | ~1/6 de vuelta |
| `STATUS` con un papel en el ITR del carrusel | `itrC=1` con papel, `itrC=0` sin él |
| `HOME CAR` | Gira despacio hasta que la bandera entra al ITR y va a la cubeta 1: `OK HOME CAR` |
| `CAR 1` … `CAR 6` | Cada cubeta queda frente al haz. Si todas quedan corridas lo mismo: `SET CAROFF n` (pasos) y `HOME CAR` otra vez |
| Tapar el ITR para que nunca vea la bandera y `HOME CAR` | Tras ~1,2 vueltas: `ERR HOME CAR: no encontro la bandera` |

Si gira al revés de lo que quieres, invierte una bobina (con los 12 V apagados) o cámbialo en el código.

## 5. Barrido (ULN2003 + 28BYJ-48 de 12 V)

| Prueba | Qué debes ver |
|---|---|
| `SSTEP 500` | El carro se mueve. `SSTEP -500` lo devuelve |
| Sentido | `SSTEP +` debe **alejar** el carro del orden 0 (hacia el rojo). Si no, pon `DIR_SIGN -1` en `motor_sweep.c` |
| Calibrar mm por medio paso | `SSTEP 4000` y mide con regla cuánto avanzó la cremallera: `SET MMPS <mm>/4000` (por defecto 0,00925 mm) |
| `STATUS` con papel en el ITR del barrido | `itrS=1` / `itrS=0` |
| `HOME SW` | Baja hasta la bandera: `OK HOME SW` |
| `LAMBDA 550` | El carro va a ~31,6 mm del orden 0 |
| `SCAN 400 700 10` | 31 líneas `D,...`. Cualquier tecla lo detiene |

Si el orden 0 no queda en el ITR exacto, mide dónde cae el verde y ajusta `SET Y0 <mm>`.

## 6. Robustez (requisito de Taller V)

- 30 minutos con `STREAM ON` sin que el latido se detenga ni aparezca el mensaje de arranque otra vez.
- Durante el STREAM: desconectar y reconectar un sensor, tapar los ITR, mandar comandos inválidos. Siempre debe responder `ERR ...` y seguir.

## Parámetros que se pierden al apagar

`SET MMPS`, `SET Y0`, `SET N`, `SET CAROFF`, `GAIN` e `INTEG`. Cuando los tengas medidos, cámbialos en el código (`app.c`, `motor_car.c`) para que queden fijos.
