# Compra única, pines y montaje: espectrofotómetro de barrido

Versión del 12-dic-2026 (MDF de 5 mm, motor QH4-4276 / STP-42D166 en el carrusel, OLED ya disponible; plan A sin lupa). Las cotas, los STL y las dudas de diseño están en [DISENO_Y_MATERIALES.md](DISENO_Y_MATERIALES.md).

---

## 1. Compra única en I+D

Fuente: [didacticaselectronicas.com](https://www.didacticaselectronicas.com). Existencias leídas el 11-dic. La del A4988 no se pudo leer: confírmala antes de ir.

| # | Ítem | SKU | Precio (COP) | Existencias | Cant. | Subtotal |
|---|---|---|---|---|---|---|
| 1 | Sensor TSL2561 (detector de referencia) | GY-2561 | 14.451,36 | 13 | 1 | 14.451 |
| 3 | **Driver A4988 con disipador** (carrusel: el STP-42D166 es bipolar de 4 hilos) | TAR-A4988 | 5.445,44 | por confirmar | 1 | 5.445 |
| 4 | Adaptador 12 V 2 A | ADAP-12V-2A-F | 9.320,08 | 78 | 1 | 9.320 |
| 5 | Cable DC hembra 5,5 × 2,1 mm | CA-F-2.1-22AWG-15CM | 2.464,49 | 69 | 1 | 2.464 |
| 6 | LED 10 mm alta intensidad blanco | LED-10-BL-C | 416,50 | 455 | 3 | 1.250 |
| 7 | LM317T: uno para la fuente de corriente del LED y otro para los 5 V del 28BYJ-48 | LM317T-ORIG | 1.675,52 | 163 | 2 | 3.351 |
| 8 | 2N2222 (encender y apagar el LED) | 2N2222 | 95,20 | 3777 | 3 | 286 |
| 9 | Fotointerruptor ITR9608 (homing) | ITR9608 | 797,30 | 15 | 3 | 2.392 |
| | | | | | **Total** | **≈ 39.000** |

Además (I+D o ferretería): un disipador TO-220 para el LM317 de 5 V, un condensador electrolítico de 100 µF / 25 V para VMOT del A4988, resistencias (220 Ω, 1 kΩ, 10 kΩ y 68 Ω para el LM317 del LED), cables Dupont, ~14 tornillos M3 con tuerca y cuchillas para las rendijas.

**Qué cambió desde la lista anterior:**
- **OLED:** sale de la lista; ya la tienes. Ahora es una de **1,3"** (casi siempre con controlador SH1106, no SSD1306).
- **28BYJ-48:** no se compra. El barrido usa el de 5 V con ULN2003 que ya tienes, alimentado a 5 V desde los 12 V con el segundo LM317 (con disipador).
- **A4988:** obligatorio: el STP-42D166 es bipolar (4 hilos, 0,7 A) y el ULN2003 no lo puede mover.
- **LED de 12 V 1 W y LEDs de color de 1 W:** salen; la carcasa impresa es para el LED de 10 mm.

**¿Otro STM32?** No. La Nucleo-F411RE trae el ST-LINK con puerto serie virtual (para `picocom`) y le sobran pines, timers, I2C, USART y DMA.

---

## 2. Pines de la Nucleo-F411RE y alimentación

El mapa completo (pines, AF, relojes, diagrama y cableado) está en [PINES_NUCLEO.md](PINES_NUCLEO.md). Resumen:

| Función | Pines (en la tarjeta Breadboard_NucleoSTM) |
|---|---|
| Consola `picocom` | USART2: PA2 / PA3 (por el USB del ST-LINK) |
| ESP32 (fase 2) | USART6: PC6 TX / PC7 RX (J6 "USB-SERIAL") |
| 2 TSL2561 + OLED | I2C1: PB8 SCL / PB9 SDA (fila superior) |
| Carrusel (A4988) | DIR PA8, STEP PB10 (TIM2_CH3), EN PB5 (fila superior, seguidos) |
| LED (2N2222) | PC4 (fila superior) |
| Barrido (ULN2003) | PC0, PC1, PB0, PA4 (J3) |
| Homing barrido / carrusel | PA1 (EXTI1) / PA0 (EXTI0) (J3) |
| Latido | PH1 (J1), conmutado por la interrupción de TIM9 |

**Alimentación:**
- **12 V del adaptador:** VMOT del A4988 (con el condensador de 100 µF pegado a sus pines), el LM317 del LED, el LM317 de 5 V y el LM2596.
- **5 V (LM317 con disipador):** "+" del ULN2003 del 28BYJ-48 de 5 V. No lo saques del pin 5V de la Nucleo: el motor pide ~240 mA.
- **5 V del ESP32 (LM2596, módulo HW-155 CC/CV):** solo para el ESP32, por su pin 5V/VIN. Ajusta CV a 5,0 V en vacío antes de conectarlo y pon CC al máximo; la tercera perilla solo cambia los LEDs de carga. No conectes a la vez el USB del ESP32 y el VIN.
- **Tierra común:** Nucleo, adaptador, A4988, ULN2003, LM2596 y ESP32.
- **Nunca** conectes 12 V a un pin de la Nucleo.
- **Nunca** desconectes el motor con el A4988 energizado: se daña.

---

## 3. Orden de montaje

0. **Antes de pintar** (no necesitan piezas impresas): taladra el Ø10 del eje en la pared frontal (centro a 49,5 mm del piso interior y a 125 mm de la cara interior de la pared B; guía de 3 mm primero y una tabla detrás para que el MDF no se astille) y el pasacables de Ø16 en la pared B (centro a ~140 mm de la pared frontal y ~15 mm del piso; por ahí pasa el conector de 5 pines del 28BYJ-48). Los agujeros M3 del piso y de la carcasa del LED se marcan después, con las piezas como plantilla.
1. Pinta o forra el interior de **negro mate**.
2. Atornilla la barra amarilla (y la naranja solo en el plan B) por los agujeros de la pared B. Pasa un hilo o un láser por el eje: el centro del agujero amarillo debe quedar a 49,5 mm del piso. Quita la tapa negra y la rejilla vieja del PVC, pega la lámina de rejilla en la pieza `08` y métela en el extremo del PVC del lado de la cubeta, con la muesca arriba (DISENO §3).
3. Presenta la carcasa del LED en la pared frontal, con la ventana en el eje. Marca y taladra los 2 agujeros M3 y el de Ø10.
4. Solo plan B: mide la **focal de la lupa** (DISENO §2).
5. Monta el carrusel: el motor entra por debajo en la funda `02` y se atornilla por la cara con 4 M3 × 6 avellanados; la funda se atornilla al piso por sus 4 patas. Pon el ITR y encaja el disco sobre el piñón. Aprieta los 2 prisioneros con la cubeta 1 frente al haz y la bandera dentro del ITR.
6. Monta el actuador: `Case` en la base, el 28BYJ-48 con el piñón `13mm_M`, y la cremallera `09` (dientes hacia el piñón) con el carro en su punta. En el plan B, con un papel en la ranura del carro, corre la base hasta que el espectro se vea nítido y aprieta los tornillos.
7. Pega las cuchillas: primero la rendija de entrada y luego la del detector.

## 4. Problemas de montaje y cómo prevenirlos

| # | Problema | Prevención |
|---|---|---|
| 1 | Plan A: pico ancho o corrido | Ventana de la rejilla demasiado ancha: con 40 mm la banda pasa de ~12 a 30–90 nm. Usa la ventana de 5 mm de la `08` y que la lámina no sobresalga del rebaje |
| 2 | Rendija y rejilla cruzadas | Rendija vertical y líneas de la rejilla paralelas a ella: el arcoíris se abre en horizontal (`08` con la muesca arriba) |
| 3 | Elementos a distinta altura | Todo a 49,5 mm; hilo o láser antes de apretar |
| 4 | Luz parásita | Interior negro, tapa del LED puesta, cartulina negra entre el carrusel y la amarilla; CH1 del TSL2561 cerca de cero |
| 5 | Carrusel excéntrico o que patina | Buje al diámetro real del eje y prisionero M3 contra el plano del eje |
| 6 | Pasos perdidos en el carrusel | Corriente bien ajustada (Vref), aceleración suave y homing en cada ciclo |
| 7 | Juego del reductor del barrido | Aproxima siempre desde el mismo lado |
| 8 | Cable del detector que tira | Cable de cinta flexible con bucle de holgura; I2C de menos de 30 cm |
| 9 | Dos TSL2561 con la misma dirección | ADDR de la referencia a GND; escanea el bus: 0x29, 0x39 y 0x3C |
| 10 | Deriva del LED | LM317 en modo corriente, 10 min de calentamiento y detector de referencia |
| 11 | Motor caliente | EN = 1 (A4988) o IN = 0 (ULN2003) cuando el motor está quieto |
| 12 | 12 V en un pin del STM32 | Revisa con el multímetro antes de conectar la Nucleo |

---

## 5. Colorantes: referencias exactas

Compra **colorante de un solo componente**: la etiqueta debe traer **un solo** número E. Los geles de colores "rosa", "verde" o "morado" son mezclas y no sirven.

| Colorante | E / FD&C | C.I. | CAS | λmáx | ε aprox. (L·mol⁻¹·cm⁻¹) | M (g/mol) | Para A = 0,1–1 (ℓ = 1 cm) |
|---|---|---|---|---|---|---|---|
| **Azul brillante FCF** | E133 / Azul 1 | 42090 | 3844-45-9 | ~630 nm | ~1,3 × 10⁵ | 792,9 | **0,6–6 mg/L** |
| **Tartrazina** | E102 / Amarillo 5 | 19140 | 1934-21-0 | ~427 nm | ~2,7 × 10⁴ | 534,4 | **2–20 mg/L** |
| **Rojo allura AC** | E129 / Rojo 40 | 16035 | 25956-17-6 | ~504 nm | ~2,5 × 10⁴ | 496,4 | **2–20 mg/L** |

**Dónde conseguirlos:**
- Polvo de grado alimentario de un solo componente, con ficha técnica.
- En grado reactivo: tartrazina Sigma-Aldrich [T0388](https://sigmaaldrich.com/AR/es/product/sigma/t0388) o Thermo [A17682](https://www.thermofisher.com/order/catalog/product/es/es/A17682.14). Pregunta primero en el almacén de reactivos de la facultad.
- Colorante líquido de supermercado, solo si trae un único colorante: expresa los patrones en % v/v.

**Preparación:** solución madre de 100 mg/L y diluciones con jeringa. La pureza se cancela si patrones y muestras salen del mismo frasco.
