# Plan y estado del proyecto: espectrofotómetro de barrido

Corte: **martes 15-dic-2026**.

| Materia | Entrega | Formato |
|---|---|---|
| **Taller V** | **Jueves 17-dic, 2:30 p. m.** (intentando cambiarla al viernes 18) | 25 min en la mesa del laboratorio donde está el montaje, como en el examen |
| Instrumentación Virtual | Jueves 17-dic, 1:00 p. m. | Informe con características estáticas y dinámicas |

Documentos: [DISENO_Y_MATERIALES.md](DISENO_Y_MATERIALES.md) · [COMPRA_Y_MONTAJE.md](COMPRA_Y_MONTAJE.md) · [PINES_NUCLEO.md](PINES_NUCLEO.md) · [protocolo.md](../protocolo.md) · [MOTORES.md](MOTORES.md) · [diagrama_optica.svg](../hardware/diagrama_optica.svg) · [modelo3d.html](../hardware/modelo3d.html)

---

## Avance global: **≈ 48 %**

`██████████░░░░░░░░░░` 48 %

El porcentaje está ponderado por esfuerzo, no por número de tareas. Si una fase avanza, cambia su columna "Avance" y recalcula: aporte = peso × avance.

| # | Fase | Peso | Avance | Aporte | Estado |
|---|---|---|---|---|---|
| 1 | Concepto, óptica, cotas, modelo 3D y STL | 15 % | 100 % | 15,0 | ✅ Hecho |
| 2 | Documentación técnica (pines, diagrama, compra, montaje) | 5 % | 95 % | 4,8 | ✅ Casi |
| 3 | Compras | 5 % | 80 % | 4,0 | 🔄 Falta el jack DC y los colorantes |
| 4 | Impresión 3D (11 piezas) | 8 % | 100 % | 8,0 | ✅ Piezas recibidas (15-dic) |
| 5 | Cableado y pruebas en protoboard | 12 % | 65 % | 7,8 | 🔄 Conectado todo menos el homing y el ESP32; falta probar |
| 6 | Montaje mecánico y alineación en la caja | 12 % | 5 % | 0,6 | ⏳ Espera las piezas |
| 7 | Firmware del STM32 | 18 % | 40 % | 7,2 | 🔄 Todos los módulos escritos y compilando (16-dic); falta probarlos en la placa: `firmware/stm32/PRUEBAS.md` |
| 8 | ESP32 e interfaz inalámbrica | 7 % | 5 % | 0,4 | ⏳ Solo para Virtual |
| 9 | Calibración y caracterización | 10 % | 0 % | 0,0 | ⏳ Pendiente |
| 10 | Informe y sustentación | 8 % | 10 % | 0,8 | ⏳ Pendiente |
| | **Total** | **100 %** | | **≈ 48** | |

---

## 1. Requisitos de Taller V y cómo los cumple el equipo

Fuente: enunciado "Proyecto Final - Taller V (2.0)". Se evalúa: (1) ¿funciona? (2) ¿sabes explicar cada componente y el programa? (3) si algo falla, ¿sabes explicar por qué?

| Requisito | Cómo se cumple | Estado |
|---|---|---|
| El MCU del semestre | Nucleo-F411RE | ✅ |
| El lenguaje y las herramientas del semestre | C por registros + CMSIS, STM32Cube for VS Code (base copiada de `week-11/Parcial`) | ✅ |
| **≥ 2 salidas con control adecuado** (un LED encendido o un motor sin control no cuentan) | **OLED** (λ, cubeta, lectura) + **carrusel** (STP-42D166 con A4988: pasos contados, homing, posición absoluta) + **barrido** (28BYJ-48: medios pasos con TIM5, homing) | ⏳ Firmware |
| **≥ 2 entradas** (un botón no cuenta) | **2 TSL2561** (intensidad de luz, I2C) + **2 ITR9608** (posición de origen, EXTI) | ⏳ Firmware |
| **UART para configurar el equipo**: leer sensores, hacer las mismas acciones que las entradas y conocer el estado | USART2 por el ST-LINK (`picocom`) con los comandos de `protocolo.md`: `STATUS`, `STREAM`, `HOME`, `CAR n`, `LAMBDA x`, `LED on/off`, `DARK`… | ⏳ Firmware |
| **Funcionar toda la presentación sin reiniciar ni reprogramar** | Timeouts en I2C y en el homing; ante un fallo responder `ERR ...` y seguir. Prueba de 30 min seguidos antes del día | ⏳ Pendiente |
| Saber explicar cada elemento y el programa | Escribir tú cada módulo y preparar el guion de la demo (§5) | ⏳ |

**El ESP32 no cuenta para Taller V.** Se presenta por el USB de la Nucleo. El ESP32 es para Instrumentación Virtual.

---

## 2. Lo logrado

### Fase 1: diseño (100 %)
- [x] Concepto final: LED de 10 mm → rendija → carrusel de 6 cubetas → rejilla de 500 l/mm → rendija + TSL2561 sobre cremallera. Plan A sin lupa y plan B con lupa.
- [x] Resolución simulada: 10–15 nm con la ventana de 5 mm.
- [x] Cotas de la caja, eje a 49,5 mm, barrido de 400–700 nm (y = −22,6 a −41,3 mm).
- [x] Medidas reales confirmadas el 12-dic.
- [x] 11 STL sin errores (~132 g de PLA), incluida la `08` portarrejilla (14-dic).
- [x] Modelo 3D y revisión de choques.

### Fase 2: documentación (95 %)
- [x] Lista de compra, mapa de pines, diagrama de conexiones, orden de montaje y notas de firmware.
- [x] R_set del LED: 68 Ω (~18,4 mA).
- [x] Divisor del LM317 de 5 V: R1 = 220 Ω (OUT–ADJ), R2 = 680 Ω (ADJ–GND) → ≈ 5,1 V.
- [x] Repo `scanning-grating-spectrophotometer` con hardware, docs y firmware (14-dic).
- [ ] Anotar el Vref del A4988 cuando lo midas.

### Fase 7: base del firmware (10 %)
- [x] `firmware/stm32`: CMake + STM32Cube, startup, linker y CMSIS del F411 dentro del repo. Compila en Debug y Release.

---

## 3. En curso

### Fase 3: compras (70 %)
- [x] I+D: TSL2561, A4988, adaptador de 12 V, LEDs de 10 mm, LM317 ×2, 2N2222, ITR9608 ×3.
- [x] LM2596 (módulo HW-155 CC/CV): solo para el ESP32. Ya trae 220 µF en la salida, así que no hace falta otro condensador.
- [ ] Jack DC hembra con bornera (para no cortar el adaptador).
- [ ] Opcional: lente convergente de f ≈ 50 mm, Ø 25–40 mm, como respaldo del plan B. Antes, mide la focal de la lupa que ya tienes.
- [ ] **Colorantes E133, E102 y E129** (un solo número E cada uno). Si no aparecen, haz la demo con tinta o jugo de remolacha y explícalo en el informe.
- [ ] Ferretería: tornillos M3, prisioneros, cuchillas, pintura o cartulina negra mate.

### Fase 4: impresión 3D (100 %)
- [x] STL enviados a imprimir.
- [x] Piezas recibidas (15-dic).
- [ ] Pegar la lámina de rejilla en la `08_porta_rejilla`, con las líneas verticales.
- [ ] Revisar el ajuste: buje en el piñón Ø13, motor en la funda `02`, ITR en sus bolsillos, TSL2561 en sus rieles, cremallera en el Case.

### Fase 5: cableado y pruebas en protoboard (65 %)
Conectado:
- [x] 12 V, tierra común, condensador de 100 µF en VMOT.
- [x] LM317 del LED (68 Ω) + 2N2222 en PC4.
- [x] LM317 de 5 V (220 / 680 Ω) con disipador → ULN2003 + 28BYJ-48.
- [x] A4988 + STP-42D166; TSL2561 ×2 y OLED en I2C1.

Falta conectar:
- [ ] **Homing:** los 2 ITR9608 con 3 cables Dupont cada uno. 220 Ω y 10 kΩ en la protoboard; PA0 carrusel, PA1 barrido.
- [ ] ESP32 (solo para Virtual): 3 cables a J6 y 5V/VIN desde el LM2596. Antes: CV a 5,0 V en vacío y CC al máximo.

Falta probar, con el multímetro y luego con el firmware:
- [ ] 5,1 V en OUT del LM317 sin carga; 12 V solo en su riel.
- [ ] ~18 mA en el LED.
- [ ] Vref del A4988 según su Rs (R100 → 0,40 V para 0,5 A); luego 200 pasos = 1 vuelta.
- [ ] Bobinas del STP-42D166 identificadas con el multímetro.
- [ ] Escaneo I2C: 0x29, 0x39 y 0x3C.
- [ ] ITR: ~0 V sin bandera y ~3,3 V con un papel en la ranura.

---

## 4. Pendiente

### Fase 7: firmware del STM32, en orden de prueba
Los pasos 1–5 se pueden probar **ya**, sin las piezas ni el homing. Cada paso se prueba antes de pasar al siguiente.

| # | Módulo | Prueba sin piezas |
|---|---|---|
| 1 | [ ] Reloj a 100 MHz, latido con TIM9 en PH1, consola USART2 con eco | El LED parpadea y `picocom` devuelve lo que escribes |
| 2 | [ ] I2C1: escaneo, TSL2561 (CH0/CH1) y OLED de 1,3" (SH1106) | Aparecen 0x29/0x39/0x3C; tapar el sensor baja CH0; texto en la OLED sin franja de basura a un lado |
| 3 | [ ] LED (PC4) + intérprete: `LED on/off`, `DARK`, `STATUS`, `STREAM` | CH0 sube con el LED encendido |
| 4 | [ ] A4988: STEP con TIM2_CH3 (N pulsos exactos), DIR, EN; comando de N pasos | Marca en el piñón: 200 pasos (o 3200 a 1/16) = 1 vuelta exacta |
| 5 | [ ] 28BYJ-48 con TIM5 (medios pasos); comando de N pasos | ~4096 medios pasos = 1 vuelta |
| 6 | [ ] Homing con EXTI0/EXTI1 → `HOME`, `CAR n`, `LAMBDA x` | Bandera en la ranura del ITR (con las piezas o a mano) |
| 7 | [ ] Pantalla de estado en la OLED: λ, cubeta, lectura | — |
| 8 | [ ] `SCAN`, `RUN` y `CAL` | Con la caja montada |
| 9 | [ ] **Robustez (Taller V):** timeouts en I2C y homing, `ERR` sin colgarse, 30 min seguidos sin reinicio | Desconectar un sensor en marcha: debe responder `ERR` y seguir |
| 10 | [ ] USART6 hacia el ESP32 con el mismo intérprete | Solo para Virtual |

### Fase 6: montaje mecánico (5 %)
- [ ] Taladrar el Ø10 de la pared frontal y el pasacables de Ø16 en la pared B; pintar de negro mate.
- [ ] Barra amarilla con la `08`; carcasa del LED, carrusel y actuador con sus ITR.
- [ ] Rendijas de 0,5 mm y alineación: arcoíris horizontal sobre un papel en la ranura del carro.

### Fase 8: ESP32 (5 %), solo para Virtual
- [ ] Puente UART2 (GPIO16/17) ↔ Wi-Fi; alimentación por el LM2596 (nunca a la vez que el USB).
- [ ] Panel en Python o LabVIEW (prácticas 1–3).

### Fase 9: calibración y caracterización (0 %)
- [ ] Calibración posición → λ con el orden 0 y picos conocidos.
- [ ] Espectros, curva de 3 patrones y 2 muestras.
- [ ] Estáticas: linealidad, sensibilidad, resolución, límite de detección, repetibilidad y error. Dinámicas: calentamiento del LED, deriva, tiempo de medida y de barrido.

### Fase 10: informe y sustentación (10 %)
- [x] Anteproyecto y plantilla LaTeX.
- [ ] Cambios frente al anteproyecto y por qué; resultados con incertidumbres.

---

## 5. Calendario

| Día | Mecánica | Electrónica y firmware | Otros |
|---|---|---|---|
| Mar 15 | Taladros y pintura, si no están | Firmware pasos 1–3; medir voltajes; Vref | Ajustar el LM2596 a 5,0 V; comprar jack DC y colorantes |
| **Mié 16 (hoy)** | Montar el carrusel y el actuador; prueba óptica (arcoíris) | Pasos 1–5 del firmware; cablear los ITR | Pedir el cambio de Taller V al viernes |
| **Jue 17** | Alineación y rendijas | Pasos 6–9; prueba de 30 min sin reinicio | **Virtual 1:00 p. m.; Taller V 2:30 p. m.** (si no se cambia) |
| **Vie 18** | — | Congelar el firmware | Taller V, si se logra el cambio |

**Ruta crítica:** piezas impresas → montaje → homing → demo completa. El firmware de los pasos 1–5 no depende de las piezas.

### Guion de la demo de Taller V (25 min)
1. Encender y mostrar el latido y la OLED; `STATUS` por `picocom`.
2. `HOME`: los dos ejes buscan su ITR y explicas EXTI y la bandera.
3. `CAR 1` … `CAR 6`: el carrusel cambia de cubeta. Explicas TIM2, los N pulsos y el A4988.
4. `LAMBDA x` o `SCAN`: el detector se mueve. Explicas TIM5, el ULN2003 y la relación posición → λ.
5. `LED on/off` y `STREAM`: lectura del TSL2561 en vivo. Tapas el haz y la lectura baja. Explicas I2C.
6. Medida de una muestra frente al blanco: absorbancia en la OLED y en la consola.

### Mínimo para Taller V vs. deseable

| Mínimo (no negociable) | Deseable |
|---|---|
| OLED + 2 motores con homing y posición controlada | Barrido completo con `SCAN` y espectro graficado |
| 2 TSL2561 + 2 ITR leídos | Los 3 colorantes con su curva |
| Comandos UART para leer, mover y ver el estado | Panel por Wi-Fi (Virtual) |
| Sin reinicios en 25 min | Plan B con lupa |

---

## 6. Pendientes por confirmar

| Ítem | Cómo resolverlo |
|---|---|
| Vref del A4988 | I = Vref / (8 · Rs); lee la Rs de tu placa (R050, R100 o R200) |
| Voltaje del 28BYJ-48 (la etiqueta dice 12 V) | Mide de rojo a cada cable: ~50 Ω → versión de 5 V (se queda en el LM317); ~130–200 Ω → versión de 12 V (el "+" del ULN2003 va a 12 V) |
| Pin 1 del conector J6 | Medir con el multímetro antes de usarlo |
| Pin del LED de latido de la tarjeta | Se asumió PH1; si no parpadea, prueba PH0 |
| Controlador de la OLED de 1,3" | Casi siempre SH1106. Si con el driver del SSD1306 la imagen sale corrida 2 px o revuelta, es SH1106 |
| Antena del ESP32 | Si el módulo tiene el zigzag de cobre (WROOM-32), no hace falta |
| Cita de Taller V | Jueves 2:30 p. m.; se busca cambiarla al viernes 18 |
