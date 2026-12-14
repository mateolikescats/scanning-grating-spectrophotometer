# Plan y estado del proyecto: espectrofotómetro de barrido

Corte: **domingo 13-dic-2026**. Entrega: **miércoles 16-dic-2026** (quedan 3 días).

Documentos: [DISENO_Y_MATERIALES.md](DISENO_Y_MATERIALES.md) · [COMPRA_Y_MONTAJE.md](COMPRA_Y_MONTAJE.md) · [PINES_NUCLEO.md](PINES_NUCLEO.md) · [protocolo.md](../protocolo.md) · [modelo3d.html](../hardware/modelo3d.html)

---

## Avance global: **≈ 31 %**

`██████░░░░░░░░░░░░░░` 31 %

El porcentaje está ponderado por esfuerzo, no por número de tareas. El diseño ya está cerrado, pero pesa poco frente a lo que falta (firmware, montaje y caracterización). Si una fase avanza, cambia su columna "Avance" y recalcula: aporte = peso × avance.

| # | Fase | Peso | Avance | Aporte | Estado |
|---|---|---|---|---|---|
| 1 | Concepto, óptica, cotas, modelo 3D y STL | 15 % | 100 % | 15,0 | ✅ Hecho |
| 2 | Documentación técnica (pines, diagrama, compra, montaje) | 5 % | 90 % | 4,5 | ✅ Casi |
| 3 | Compras (I+D, ferretería, colorantes) | 5 % | 50 % | 2,5 | 🔄 En curso |
| 4 | Impresión 3D (11 piezas) | 8 % | 30 % | 2,4 | 🔄 En curso |
| 5 | Cableado y pruebas en protoboard | 12 % | 30 % | 3,6 | 🔄 En curso |
| 6 | Montaje mecánico y alineación en la caja | 12 % | 5 % | 0,6 | ⏳ Pendiente |
| 7 | Firmware del STM32 | 18 % | 5 % | 0,9 | ⏳ Pendiente |
| 8 | ESP32 e interfaz inalámbrica | 7 % | 5 % | 0,4 | ⏳ Pendiente |
| 9 | Calibración y caracterización | 10 % | 0 % | 0,0 | ⏳ Pendiente |
| 10 | Informe y sustentación | 8 % | 10 % | 0,8 | ⏳ Pendiente |
| | **Total** | **100 %** | | **≈ 31** | |

Supuestos: las compras y la impresión van a la mitad y a un tercio porque están en curso y las piezas llegan mañana o el lunes. El 5 % del firmware y del ESP32 es el código reutilizable del curso (`stm32-course`, repo `esp32-virtual-instrumentation`). Ajusta estos números con lo que tengas realmente.

---

## 1. Lo logrado

### Fase 1: diseño (100 %)
- [x] Concepto final: LED de 10 mm → rendija → carrusel de 6 cubetas → rejilla de 500 l/mm → rendija + TSL2561 sobre cremallera. Plan A sin lupa y plan B con lupa.
- [x] Simulación de la resolución: 10–15 nm con la ventana de 5 mm.
- [x] Cotas de la caja de MDF de 5 mm, eje a 49,5 mm, barrido de 400–700 nm (y = −22,6 a −41,3 mm).
- [x] Medidas reales confirmadas el 12-dic: agujeros a 31 mm, resalte de 1,5 mm, ventana de 5 mm, PVC de 38,2 mm.
- [x] Generador paramétrico `hardware/stl/generar_stl.py` y 11 STL sin errores (~132 g de PLA), con la `08` portarrejilla (14-dic).
- [x] Modelo 3D interactivo con los dos agujeros a taladrar.
- [x] Revisión de choques en todo el barrido y en una vuelta del disco.

### Fase 2: documentación técnica (90 %)
- [x] Lista de compra única con precios (~39.000 COP en I+D).
- [x] Mapa de pines de la tarjeta Breadboard_NucleoSTM v3 con buses, relojes y AF (`PINES_NUCLEO.md`).
- [x] Diagrama de conexiones en SVG.
- [x] Orden de montaje, problemas típicos y referencias de colorantes.
- [x] Notas de firmware: comandos, TSL2561, absorbancia con referencia.
- [x] R_set del LED: 68 Ω (~18,4 mA).
- [ ] Anotar en el diagrama los valores que calcules: R2 del LM317 de 5 V y Vref del A4988.

---

## 2. En curso

### Fase 3: compras (50 %)
- [ ] I+D: TSL2561, A4988, adaptador de 12 V, LEDs de 10 mm, LM317 ×2, 2N2222, ITR9608 ×3.
- [ ] Ferretería: ~14 M3 con tuerca, 4 M3 × 6 avellanados, 3 prisioneros M3 × 5, cuchillas, pintura o cartulina negra mate, disipador TO-220, condensador de 100 µF / 25 V, resistencias.
- [ ] **Colorantes E133, E102 y E129** (un solo número E cada uno). Es el ítem de mayor riesgo: sin ellos no hay patrones. Si no aparecen el lunes, usa agua con tinta o jugo de remolacha para la demo y explícalo en el informe.

### Fase 4: impresión 3D (30 %)
- [x] STL enviados a imprimir.
- [ ] Imprimir la `08_porta_rejilla` (nueva, 14-dic; ~7 g, ~20 min) y pegarle la lámina de rejilla.
- [ ] Recibir las piezas (mañana o el lunes) y revisar el ajuste: el buje en el piñón Ø13, el motor en la funda `02`, los ITR en sus bolsillos, el TSL2561 en sus rieles y la cremallera en el Case.

### Fase 5: cableado y pruebas en protoboard (30 %)
- [x] Mapa de pines y diagrama listos.
- [ ] Alimentación: 12 V a VMOT y a los dos LM317, tierra común. Mide con el multímetro **antes** de conectar la Nucleo.
- [ ] LM317 de 5 V: calcula R2, mide OUT en vacío y luego conecta el ULN2003.
- [ ] Fuente de corriente del LED: mide ~18 mA con el 2N2222 saturado.
- [ ] I2C1 (PB8/PB9): escaneo con 0x29, 0x39 y 0x3C.
- [ ] A4988: ajustar el Vref para ≤ 0,7 A **con el motor conectado antes de energizar**.
- [ ] ITR9608: leer 0/1 con la bandera.
- [ ] Pruebas del LED sin colorantes (`PINES_NUCLEO.md` §6).

---

## 3. Pendiente

### Fase 6: montaje mecánico (5 %)
- [ ] Taladrar el Ø10 de la pared frontal y el pasacables de Ø16 en la pared B (se puede hacer ya).
- [ ] Pintar el interior de negro mate (dejar secar toda la noche).
- [ ] Barras amarilla y naranja, con un hilo o láser a 49,5 mm.
- [ ] Carcasa del LED, carrusel con su ITR y actuador con su ITR, usando las piezas como plantilla para los M3.
- [ ] Rendijas de 0,5 mm con las cuchillas.
- [ ] Alineación: ver el arcoíris en horizontal sobre un papel en la ranura del carro.

### Fase 7: firmware del STM32 (5 %), la fase más grande
En orden. Cada paso se prueba antes de pasar al siguiente:
1. [ ] Relojes a 100 MHz, latido con TIM9 en PH1 y consola por USART2.
2. [ ] I2C1 + TSL2561: leer CH0 y CH1 de los dos sensores.
3. [ ] LED (PC4) y comandos `LED on/off`, `DARK`, `STATUS`.
4. [ ] A4988 con TIM2_CH3 (N pulsos) + homing con EXTI0 → `CAR n`.
5. [ ] 28BYJ-48 con TIM5 + homing con EXTI1 → `LAMBDA x`, `SCAN a b p`.
6. [ ] OLED: λ, cubeta y absorbancia.
7. [ ] Secuencia `RUN`: blanco → P1–P3 → M1–M2 y `CAL`.
8. [ ] USART6 hacia el ESP32 con el mismo intérprete.

### Fase 8: ESP32 e interfaz inalámbrica (5 %)
- [ ] Puente UART ↔ Wi-Fi (el ESP32 solo reenvía).
- [ ] Panel en Python o LabVIEW, reutilizando las prácticas 1–3: espectro, curva de calibración y concentraciones.

### Fase 9: calibración y caracterización (0 %)
- [ ] Calibración posición → λ: orden 0 y picos conocidos (fluorescente, láser rojo o verde, LEDs de color).
- [ ] Espectro del blanco y de los 3 colorantes; elegir la λ de cada uno.
- [ ] Curva de 3 patrones por colorante y 2 muestras (requisito del profesor).
- [ ] Características estáticas: linealidad (R²), sensibilidad, resolución, límite de detección, repetibilidad (≥ 5 repeticiones) y error frente al valor preparado.
- [ ] Características dinámicas: calentamiento del LED (10 min), deriva con y sin referencia, tiempo de una medida y de un barrido.

### Fase 10: informe y sustentación (10 %)
- [x] Anteproyecto (2-nov) y plantilla LaTeX de la UNAL.
- [ ] Sección de cambios frente al anteproyecto: barrido con rejilla en lugar de LED fijo, TSL2561 en lugar de OPT101, carrusel con A4988, y por qué.
- [ ] Resultados de la fase 9 con incertidumbres.
- [ ] Demo preparada: `RUN` completo desde el celular o el PC.

---

## 4. Calendario hasta la entrega

| Día | Mecánica | Electrónica y firmware | Otros |
|---|---|---|---|
| **Dom 13 (hoy)** | Taladrar los dos agujeros y pintar el interior | Cablear la protoboard; firmware pasos 1–3 (consola, I2C, LED) | Calcular R2 y Vref |
| **Lun 14** | Recibir las piezas, revisar el ajuste y montar el carrusel y el actuador | Pasos 4–5 (motores y homing); ajustar el Vref | Comprar colorantes y ferretería |
| **Mar 15** | Rendijas y alineación | Pasos 6–8 (OLED, `RUN`, USART6); puente del ESP32 | Calibración λ, patrones, muestras y caracterización |
| **Mié 16** | — | Congelar el firmware | Informe y demo |

**Ruta crítica:** piezas impresas → montaje → alineación → calibración. Todo lo que no dependa de las piezas (cableado, firmware 1–5, taladros, pintura) hazlo **antes** de que lleguen.

### Mínimo entregable vs. deseable

| Mínimo (no negociable) | Deseable (si alcanza el tiempo) |
|---|---|
| Carrusel con homing que cambia cubetas | Barrido completo con `SCAN` y espectro graficado |
| Detector a λ fija sobre la cremallera | Panel por Wi-Fi con curva de calibración |
| OLED con la lectura | Plan B con lupa |
| 3 patrones + 2 muestras de un colorante, con error | Los 3 colorantes |
| Una característica estática y una dinámica medidas | Caracterización completa |

---

## 5. Pendientes por confirmar

| Ítem | Cómo resolverlo |
|---|---|
| R2 del LM317 de 5 V | Calcúlalo con la ecuación de la hoja de datos (R1 = 240 Ω) |
| Vref del A4988 | Fórmula de "Current limiting" de Pololu, según la R de sensado de tu placa |
| Pin 1 del conector J6 | Medir con el multímetro antes de usarlo |
| Pin del LED de latido de la tarjeta | Se asumió PH1; si no parpadea, prueba PH0 |
| Líneas de la rejilla verticales | Mirarlo al alinear: el arcoíris debe abrirse en horizontal |
| ¿Taller 5 acepta la detección digital (TSL2561)? | Preguntarle al profesor el lunes |
