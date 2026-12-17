# Pines, relojes y conexiones de la Nucleo-F411RE

Versión del 17-dic-2026 (28BYJ-48 a 12 V, puente L/H del GY-2561, referencia opcional, `ZERO` sin ITR). Este archivo reemplaza la tabla de pines de COMPRA_Y_MONTAJE §2. Los AF salen de la tabla "Alternate function mapping" del datasheet del STM32F411xE (DS10314). Los registros están en el manual de referencia RM0383.

**Criterio general:** la Nucleo va montada en tu tarjeta (`Breadboard_NucleoSTM_v3_rev2`) y todo se saca de sus conectores. Cada módulo usa pines **seguidos en el mismo conector**, para que entre con un solo grupo de Dupont. Todas las señales son de 3,3 V. Ningún pin de la Nucleo recibe 5 V ni 12 V.

**Conectores de la tarjeta:**

| Conector | Pines, en orden |
|---|---|
| Fila superior (25) | PB12 · PA11 · PA12 · PC5 · PC6 · PC8 · PC9 · **PB8 · PB9** · PA5 · PA6 · PA7 · PB6 · PC7 · PA9 · **PA8 · PB10 · PB5** · PA10 · **PC4** · PB13 · PB14 · PB15 · PB1 · PB2 |
| J1, abajo (12) | PC10 · PC12 · PC11 · PD2 · BOOT0 · PB7 · PC13 · PH0 · **PH1** · VBAT · PC2 · PC3 |
| J3, abajo a la derecha (8) | **PC0 · PC1 · PB0 · PA4 · PA1 · PA0** · AVDD · AGND |
| J2, alimentación (6) | VIN · **+5V · +3V3** · E5V · **GND** · VDD |
| J6, "USB-SERIAL" (4) | 1 (sin rótulo) · **PC6 · PC7 · GND** |
| Sin conectar en la tarjeta | PA2, PA3, PA13, PA14, PA15, PB3, PB4, PC14, PC15 |

En negrita, los que usa el espectrofotómetro.

## 1. Relojes

| Bloque | Valor | Por qué |
|---|---|---|
| Fuente | HSI de 16 MHz | No depende de la revisión de la placa ni de los puentes SB16/SB50 (MCO del ST-LINK). El ±1 % del HSI alcanza para el UART a 115200 |
| PLL | M = 8 (2 MHz de entrada), N = 100 (VCO de 200 MHz), P = 2, Q = 4 | La entrada del VCO debe estar entre 1 y 2 MHz (2 MHz da menos jitter) y su salida entre 100 y 432 MHz. Q no se usa porque no hay USB |
| SYSCLK / HCLK (AHB) | 100 MHz | El máximo del F411. GPIOA, GPIOB y GPIOC cuelgan del AHB1 |
| APB1 | 50 MHz (/2) | El máximo del APB1. Lleva USART2, I2C1, TIM2 y TIM5 |
| Timers del APB1 | 100 MHz | Con el prescaler del APB distinto de 1, el reloj de los timers es el doble del PCLK |
| APB2 | 100 MHz (/1) | Lleva USART6 (ESP32), TIM9 (latido) y SYSCFG (necesario para las EXTI). Con prescaler /1, TIM9 cuenta a 100 MHz |
| Flash | 3 estados de espera, con prefetch y cachés | Lo pide la tabla de latencia del RM0383 para 90–100 MHz a 3,3 V |
| Regulador | VOS en escala 1 | Sin escala 1 no se puede subir a 100 MHz. Ajústalo antes de cambiar al PLL |
| SysTick | 1 ms desde HCLK | Tiempos de la consola, de `STREAM` y de las esperas del TSL2561 |

**Orden de arranque:** encender el reloj de PWR → poner VOS → poner la latencia de la flash → configurar y encender el PLL y esperar PLLRDY → poner los prescalers → cambiar SW al PLL y esperar SWS.

**Para que calcules tú** (capítulo RCC y el de cada periférico en el RM0383):
- `USART2->BRR` y `USART6->BRR` para 115200. No dan lo mismo: uno está a 50 MHz y el otro a 100 MHz.
- `I2C1->CR2.FREQ`, `I2C1->CCR` y `I2C1->TRISE` para 100 kHz en modo estándar.
- `TIM2` PSC/ARR para la frecuencia de STEP del carrusel, y `TIM5` para el ritmo de medios pasos del 28BYJ-48.

## 2. Mapa de pines

| Función | Pin | Conector | Modo / AF | Periférico (bus, reloj) | Por qué este pin |
|---|---|---|---|---|---|
| Consola TX | PA2 | (ST-LINK) | AF7 | USART2 (APB1, 50 MHz) | Va al puerto COM virtual del ST-LINK por el USB: `picocom` sin cables. Por eso la tarjeta no lo saca |
| Consola RX | PA3 | (ST-LINK) | AF7 | USART2 | Igual |
| I2C SCL | PB8 | Fila superior, 8 | AF4, drenador abierto | I2C1 (APB1, 50 MHz) | PB8 y PB9 quedan juntos en la tarjeta: los 2 TSL2561 y el OLED comparten un solo par de cables |
| I2C SDA | PB9 | Fila superior, 9 | AF4, drenador abierto | I2C1 | Igual |
| DIR del A4988 | PA8 | Fila superior, 16 | Salida push-pull | GPIOA (AHB1) | Solo cambia entre movimientos |
| STEP del A4988 | PB10 | Fila superior, 17 | AF1 → TIM2_CH3 | TIM2 (APB1, timer a 100 MHz) | Con un canal de timer los pulsos salen por hardware con período exacto; la CPU solo cuenta pasos en la interrupción de update |
| EN del A4988 (activo en bajo) | PB5 | Fila superior, 18 | Salida push-pull | GPIOB (AHB1) | En 1 apaga las bobinas en reposo (motor frío, menos ruido). DIR, STEP y EN quedan seguidos: un grupo de 3 Dupont |
| LED de medición (base del 2N2222) | PC4 | Fila superior, 20 | Salida push-pull | GPIOC (AHB1) | Encender y apagar el LED para medir oscuridad. Solo necesita un GPIO |
| IN1–IN4 del ULN2003 | PC0, PC1, PB0, PA4 | J3, 1–4 | Salidas push-pull | GPIO; ritmo con la interrupción de update de TIM5 (APB1, 100 MHz) | Los 4 primeros de J3: un grupo de 4 Dupont. El F411 no tiene TIM6/TIM7, por eso TIM5 |
| ITR9608 del barrido | PA1 | J3, 5 | Entrada (pull-up de 10 kΩ) | EXTI1, vector EXTI1_IRQn (SYSCFG en APB2) | Sigue en J3, junto a los motores del barrido |
| ITR9608 del carrusel | PA0 | J3, 6 | Entrada (pull-up de 10 kΩ) | EXTI0, vector EXTI0_IRQn | Línea EXTI propia: cada homing tiene su interrupción |
| ESP32 TX → RX2 del ESP32 | PC6 | J6, 2 (y fila superior, 5) | AF8 | USART6 (APB2, 100 MHz) | J6 es el conector "USB-SERIAL" de la tarjeta, con GND al lado: el ESP32 entra con un cable de 3 hilos. Fase 2 |
| ESP32 RX ← TX2 del ESP32 | PC7 | J6, 3 (y fila superior, 14) | AF8 | USART6 | Igual |
| Latido | PH1 | J1, 9 (LED de la tarjeta) | Salida push-pull, conmutada en la interrupción de update de TIM9 | TIM9 (APB2, 100 MHz), vector TIM1_BRK_TIM9_IRQn | Igual que en tu tarea. TIM9 no tiene salida en PH1 (sus canales solo salen por PA2/PA3, que son de la consola), por eso se conmuta el pin en la interrupción. PH1 queda libre porque el reloj es HSI y el HSE está apagado |
| Botón | PC13 | J1, 7 (B1 de la Nucleo) | Entrada, EXTI13 | — | Parada de emergencia o `HOME` manual |
| 3V3, 5V, GND | — | J2 | — | — | 3V3 para sensores y lógica; 5V (del USB) solo para los LED de los ITR |

**No uses:** PA13/PA14 (SWD) y PB3/PB4/PA15 (JTAG): la tarjeta ni siquiera los saca. Tampoco PH0 (puede llegarle el MCO del ST-LINK) ni el pin 1 de J6, que no tiene rótulo: mídelo con el multímetro antes de conectarle algo.

**Libres para lo que haga falta:** PB12, PA11, PA12, PC5, PC8, PC9, PA5, PA6, PA7, PB6, PA9, PA10, PB13–PB15, PB1 y PB2 en la fila superior; PC10–PC12, PD2, PB7, PC2 y PC3 en J1.

**Display de 7 segmentos de tu tarea:** usaba PB8 y PB9, que ahora son del I2C. Si lo vuelves a montar, cámbiale esos dos segmentos a pines libres.

**Detalles que se olvidan:**
- Para las EXTI hay que encender el reloj de SYSCFG (en el APB2). PA0 y PA1 son del puerto A, que es el valor de reset de `SYSCFG_EXTICR1`: igual escríbelo explícito.
- En I2C, configura PB8/PB9 como drenador abierto antes de activar el periférico.
- **Latido:** en tu tarea TIM9 tenía PSC = 16000 − 1 y ARR = 400 − 1 suponiendo 16 MHz. **Predice:** con TIM9 a 100 MHz y esos mismos valores, ¿cada cuánto conmuta PH1? Luego recalcula PSC y ARR (TIM9 es de 16 bits) para volver a 2,5 conmutaciones por segundo.
- Enciende el reloj de GPIOH en `RCC_AHB1ENR`.
- **Pregunta:** el ITR da 1 cuando la bandera corta el haz. Para el homing, ¿te interesa el flanco de subida o el de bajada? Depende del sentido en que llegas a la bandera; decide uno y llega siempre desde el mismo lado.
- **Pregunta:** con PWM en TIM2, ¿cómo te aseguras de que salgan exactamente N pulsos? Pista: cuenta en la interrupción de update y apaga el contador cuando llegues, o mira el contador de repetición, que solo tiene TIM1.

## 3. Cada módulo

| Módulo | Alimentación | Señales | Nota |
|---|---|---|---|
| TSL2561 principal (GY-2561) | VCC **directo al pin 3V3** de la Nucleo (mide 3,3 V en el módulo) | SCL, SDA. Puente de dirección **sin soldar** → 0x39 | Pines del módulo: VCC · GND · SCL · SDA · INT. **INT sin conectar** (se lee por sondeo). El GY-2561 no trae pin ADDR: la dirección se elige con el puente de 3 almohadillas marcado **L / H** junto al chip |
| TSL2561 de referencia | VCC directo a 3V3 | SCL, SDA. Puente **centro–L** soldado → 0x29 | En los rieles de la carcasa del LED (`04`). Centro–H daría 0x49, que el firmware no usa. **Es opcional:** si no responde, el firmware sigue en haz simple (R = 0) |
| OLED 1,3" | 3V3 | SCL, SDA → 0x3C (algunas traen 0x3D) | Salida obligatoria para Taller V. Casi siempre usa **SH1106**, no SSD1306: el driver de la de 0,96" no sirve tal cual. Revisa el orden de los pines en la serigrafía: en muchas de 1,3" VCC y GND vienen al revés |
| A4988 | VDD a 3V3. VMOT a 12 V con 100 µF / 25 V pegado a sus pines | STEP, DIR, EN. RESET unido a SLEEP. MS1–MS3 fijos con puentes a 3V3 o a GND según el micropaso | Identifica las dos bobinas del motor con el multímetro (los pares de hilos con continuidad) antes de conectar 1A/1B y 2A/2B |
| ULN2003 + 28BYJ-48 | **"+" directo a 12 V** (el motor es la versión de **12 V**: 114 Ω por fase, ~105 mA). "−" a GND. Ya no se usa el LM317 de 5 V | IN1–IN4 | Con 3,3 V en la entrada basta (ver V_I(on) en el datasheet del ULN2003). Los 4 LED rojos de la placa marcan la bobina activa: parpadean mientras gira y se apagan en reposo (el firmware suelta las bobinas) |
| ESP32 (Virtual) | 5V/VIN desde el **LM2596 (HW-155)** a 5,0 V, alimentado de los 12 V. Nunca a la vez que su USB | RX2 (GPIO16) ← PC6, TX2 (GPIO17) → PC7, GND a J6-4 | En el HW-155: CV a 5,0 V **en vacío** antes de conectarlo, CC al máximo; la 3.ª perilla solo mueve los LEDs de carga. Ya trae 220 µF en la salida. Si el ESP32 está apagado, suelta PC6 |
| ITR9608 (×2) | LED: +5V de J2 con 220 Ω | Colector con pull-up de 10 kΩ **a 3V3** → pin; emisor a GND | El pull-up va a 3V3, no a 5 V: así el pin nunca ve más de 3,3 V. Sin el ITR cableado, el pin lee 1 (bandera adentro) y `HOME` falla: usa `ZERO SW` con el sensor sobre el orden 0 y `ZERO CAR` con la cubeta 1 en el haz |
| LED de medición | 12 V → LM317 como fuente de corriente → LED → colector del 2N2222; emisor a GND | Base desde PC4 con 1 kΩ | **R_set = 68 Ω** (1/4 W) entre OUT y ADJ: ~18 mA para un LED blanco de 10 mm de 20 mA. Al LM317 le quedan ~7,4 V y disipa ~0,14 W, sin disipador. Con 1 kΩ en la base, el 2N2222 queda saturado (β forzada ≈ 7) |

**Alimentación de los sensores (lección del 17-dic):** si el VCC de un TSL2561 no llega bien a 3V3, el chip se alimenta débilmente por SDA/SCL. Así responde al `I2CSCAN` y marca ~3,1 V, pero se reinicia cada vez que empieza a medir (`ERR sensor 0x39 estaba apagado`). Lleva su VCC directo al pin 3V3, sin pasar por filas con resistencias.

**Tierra común:** GND de la Nucleo, el negativo del adaptador de 12 V, el A4988, el ULN2003, el LM317 del LED, el LM2596 y el ESP32. La Nucleo se alimenta por USB desde el PC; el adaptador de 12 V no va a ningún pin de la Nucleo.

**Pull-ups del I2C:** cada GY-2561 y el OLED suelen traer los suyos (4,7–10 kΩ). Con los 3 en paralelo quedan unos 2–3 kΩ, que está bien. Compruébalo: sin alimentar, mide la resistencia entre SDA y VCC de cada módulo. Si alguno no la trae y el total queda por encima de ~10 kΩ, pon 4,7 kΩ a 3V3.

## 4. Diagrama de conexiones

Para cablear, usa [diagrama_conexiones.svg](../hardware/diagrama_conexiones.svg): tiene los pines reales de cada módulo (el orden del A4988 es el de la placa Pololu), los colores de cable y los valores de las resistencias. El diagrama de abajo es el resumen por bloques.

```mermaid
flowchart LR
  PC["PC con picocom"] ---|"USB del ST-LINK<br/>USART2 PA2/PA3"| UART2

  subgraph NUC["Nucleo-F411RE (3,3 V)"]
    UART2["USART2 AF7"]
    I2C["I2C1 AF4<br/>PB8 SCL · PB9 SDA<br/>fila superior 8-9"]
    STEPP["PA8 DIR · PB10 STEP TIM2_CH3 AF1<br/>PB5 EN<br/>fila superior 16-18"]
    ULNP["PC0 · PC1 · PB0 · PA4<br/>J3 1-4"]
    EXTI["PA1 EXTI1 · PA0 EXTI0<br/>J3 5-6"]
    HB["TIM9 IRQ → PH1 latido<br/>J1, LED de la tarjeta"]
    LEDP["PC4 · fila superior 20"]
    UART1["USART6 AF8 · J6<br/>PC6 TX · PC7 RX"]
    V33["+3V3 · J2"]
    V5["+5V · J2 (del USB)"]
  end

  I2C ---|"I2C 100 kHz"| TSLM["TSL2561 principal<br/>0x39, puente L/H sin soldar"]
  I2C --- TSLR["TSL2561 referencia (opcional)<br/>0x29, puente centro-L"]
  I2C --- OLED["OLED 1,3\" 0x3C (SH1106)"]
  V33 --- TSLM
  V33 --- TSLR

  STEPP --- DRV["A4988<br/>VDD 3V3, RESET-SLEEP<br/>MS1-MS3 con puentes"]
  DRV --- MC["Motor carrusel<br/>STP-42D166"]

  ULNP --- ULN["ULN2003"]
  ULN --- MB["28BYJ-48 barrido"]

  EXTI ---|"pull-up 10k a 3V3"| ITRC["ITR9608 carrusel"]
  EXTI ---|"pull-up 10k a 3V3"| ITRB["ITR9608 barrido"]
  V5 ---|"220 Ω"| ITRC
  V5 ---|"220 Ω"| ITRB

  LEDP ---|"1 kΩ a la base"| Q1["2N2222"]

  PSU["Adaptador 12 V 2 A"] -->|"12 V + 100 µF"| DRV
  PSU -->|"12 V"| LM1["LM317 fuente de corriente"]
  LM1 --> LED["LED de medición"]
  LED --> Q1
  Q1 --> GND(("GND común"))
  PSU -->|"12 V directo"| ULN

  UART1 -.-|"fase 2"| ESP["ESP32 RX2/TX2"]
  PSU -->|"12 V"| BUCK["LM2596 HW-155 a 5,0 V"]
  BUCK -->|"5 V"| ESP
```

## 5. Protoboard ahora, Dupont en la caja

**En el banco (ahora):**
- Una protoboard de 400 puntos para todo lo de 3,3 V: los dos TSL2561, los pull-ups de los ITR y el 2N2222. Un riel a 3V3 y el otro a GND.
- El A4988 y el LM317 del LED en otra protoboard pequeña o en el otro extremo, con su riel de 12 V. Marca ese riel con cinta roja: un Dupont de 12 V en el riel de 3V3 quema los sensores.
- Colores: rojo 12 V, naranja 5 V, amarillo 3V3, negro GND, verde/azul I2C. Con Dupont hembra-macho desde los conectores de la tarjeta.

**En la caja (después):**
- La Nucleo, las protoboards, el A4988 y el **ULN2003 van por fuera** de la caja oscura: el ULN2003 trae 4 LEDs y la Nucleo otros 3, y cualquier luz adentro se suma a la lectura del TSL2561. Si algo tiene un LED y tiene que ir adentro, tápalo con cinta negra.
- Pasa todos los cables por un solo agujero de la pared B y séllalo con cinta negra o silicona negra.
- Dupont de 30 cm para llegar adentro. No encadenes dos Dupont; si hace falta, une con soldadura y termoencogible.
- El TSL2561 principal viaja con el carro unos 45 mm: deja una vuelta de cable libre y amárralo al carro con un cincho para que el movimiento no jale el conector.
- Trenza SDA y SCL con un hilo de GND. Por eso el I2C va a 100 kHz y no a 400 kHz: con Dupont largos el modo estándar es más tolerante, y la velocidad no importa porque cada lectura del TSL2561 tarda entre 13,7 y 402 ms de integración.

## 6. Pruebas del LED sin colorantes (prioridad)

Solo hacen falta la Nucleo, el adaptador de 12 V, el LM317 del LED, el 2N2222, los dos TSL2561, el tubo con la rejilla y una tarjeta blanca.

```mermaid
flowchart LR
  PSU["12 V"] --> LM1["LM317 fuente de corriente"] --> LED["LED"] --> Q1["2N2222"] --> GND(("GND"))
  PC4["PC4 · fila superior 20"] -->|"1 kΩ"| Q1
  LED -.->|"luz directa"| TSLR["TSL2561 ref 0x29"]
  LED -.->|"rendija, cubeta, rejilla"| TSLM["TSL2561 principal 0x39"]
  TSLR --- I2C["I2C1 PB8/PB9"]
  TSLM --- I2C
```

| # | Prueba | Qué debería pasar |
|---|---|---|
| 1 | Barrido del bus I2C | Responden 0x29 y 0x39 (y 0x3C si está el OLED). Si no responde nada, revisa los pull-ups y la tierra |
| 2 | Registro ID de cada TSL2561 | El valor que dice el datasheet (predícelo antes de leerlo) |
| 3 | LED apagado con PC4 = 0 | Lecturas cercanas a 0 en los dos: es la oscuridad que vas a restar |
| 4 | LED encendido | La referencia sube. Elige la ganancia y el tiempo de integración que la dejen lejos de la saturación (CH0 muy por debajo del máximo) |
| 5 | Deriva: 10 minutos con el LED encendido, leyendo cada segundo | La referencia sube o baja al principio y se estabiliza: ese es el calentamiento que pide el procedimiento |
| 6 | Espectro en la tarjeta a 110,6 mm de la rejilla | Azul a ~22,6 mm del eje, verde a ~31,6 y rojo a ~41,3 |
| 7 | Barrido a mano: mueve el TSL2561 principal por la tarjeta en pasos de 2 mm con una regla | Un espectro del LED hecho a mano, sin motores. Repite y compara: ¿se parecen las dos curvas? |
| 8 | Cubeta con agua (blanco) contra cubeta con algo de color | Aún sin colorantes: celofán de color, tinta de marcador diluida o jugo de remolacha (absorbe en el verde). La relación muestra/blanco tiene que bajar justo donde el líquido absorbe |

La prueba 8 es la absorbancia completa sin colorantes. Cuando lleguen el E133, el E102 y el E129, solo cambia el líquido.
