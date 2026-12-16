# Diseño, materiales y dudas: espectrofotómetro de barrido

Estado al **12-dic-2026**. Taller V: **jueves 17 o viernes 18-dic-2026**; Instrumentación Virtual: 16-dic (por confirmar).

- Modelo 3D: [modelo3d.html](../hardware/modelo3d.html). Es un solo archivo, sin internet, con selector de plan A/B.
- STL y su generador: [stl/](../hardware/stl/).
- Compra, pines y montaje: [COMPRA_Y_MONTAJE.md](COMPRA_Y_MONTAJE.md).
- Firmware, para después: [protocolo.md](../protocolo.md).

## 1. Camino óptico: dos planes

**Plan A (principal, el del preinforme de optoelectrónica, sin lupa):**
LED de 10 mm → rendija de 0,5 mm (carcasa del LED) → cubeta → **ventana de 5 mm de la pieza `08`** → lámina de rejilla de 500 l/mm pegada en la `08` (en el PVC de la amarilla) → rendija de 0,5 mm + TSL2561 sobre la cremallera.

**Plan B (si hace falta más luz o resolución):** lo mismo, más la lupa Ø40 en la pieza naranja.

En los dos planes, un segundo TSL2561 mira el LED dentro de la carcasa y corrige su deriva. **Todas las piezas impresas sirven para los dos planes.**

Sin lente, la posición del detector solo depende del ángulo de difracción:

$$ y(\lambda) = -D\,\tan\theta, \qquad \sin\theta = N\lambda, \qquad D = 110{,}6\ \text{mm (rejilla → rendija del detector)} $$

En el plan A, el **ancho horizontal de la ventana** de la pieza `08` fija la resolución: sin lente, cada punto iluminado de la rejilla manda la luz a un sitio distinto del detector. Simulé el trazo de rayos con las dos rendijas de 0,5 mm; el ancho de banda (80 % de la energía) según esa ventana da:

| Ventana (ancho horizontal) | 420 nm | 550 nm | 700 nm | Señal relativa |
|---|---|---|---|---|
| 3 mm | 10 nm | 10 nm | 11 nm | 0,6 |
| **5 mm** | **10 nm** | **11 nm** | **15 nm** | **1** |
| 8 mm | 11 nm | 14 nm | 21 nm | 1,6 |
| 40 mm (rejilla entera) | 33 nm | 55 nm | 94 nm | 8 |

La `08` ya trae la ventana de 5 mm (parámetro `ventana_rejilla`).

**Tubo de PVC (sobresale 45,1 mm de la amarilla).** Tiene que apuntar **hacia el detector**: hacia la cubeta llegaría a x ≈ 56 y chocaría con el carrusel. Hacia el detector no choca con nada del plan A, pero recorta el extremo rojo del haz difractado. Con el diámetro interior de 38,2 mm y la ventana de 5 mm:

| λ | ≤ 630 nm | 650 | 700 | 720 |
|---|---|---|---|---|
| Luz que pasa | 100 % | 98 % | 69 % | 57 % |

En la absorbancia no importa, porque se divide la medida del blanco entre la de la muestra en la misma posición y el recorte se cancela; solo baja la señal en el rojo. El E133 (pico en ~630 nm) pasa completo. Si quieres el rango entero hasta 720 nm, corta el tubo para que sobresalga 38 mm o menos.

**Plan B:** la lupa (x = 139,7) quedaría dentro del tubo. Si se retoma, hay que acortar el tubo o rediseñar esa parte.

Las bandas de los colorantes miden más de 80 nm, así que 10–15 nm alcanza. Si la señal queda baja, abre las rendijas a 1 mm: la banda sube a ~17 nm y la señal se cuadruplica.

## 2. Cotas (MDF de 5 mm; interior 227,8 × 227,8 × 92,4 mm)

Marco del modelo: **x** a lo largo del haz (0 = cara interior de la pared frontal); **y** lateral (0 = eje; negativo hacia la **pared B**, la de los agujeros); **z** desde el piso.

| Elemento | Posición |
|---|---|
| Eje óptico | z = **49,5**, a 125 mm de la pared B |
| Barras amarilla / naranja | x = 104,7 / 123,1, atornilladas por los agujeros de la pared B (a la mitad de la pared). No van pegadas |
| Rendija de entrada | x = −8 (carcasa del LED, por fuera de la pared) |
| Tubo de la rejilla | pieza `08` en el extremo del PVC del lado de la cubeta; la lámina queda en x = 104,7 (mitad de la amarilla); el tubo sale hacia el detector hasta x = 153,3 |
| Cubeta en el haz | x = 55; carrusel centrado en y = +25. El haz pasa **10 mm sobre el fondo** de la cubeta: llénala con ≥ 2,5 ml |
| Rendija del detector | x = **215,3**, con 6,5 mm de margen a la pared del fondo |
| Barrido, plan A | 400 nm → y = −22,6; 550 → −31,6; 700 → −41,3. Orden 0 en y = 0 (homing con el ITR) |
| Barrido, plan B (f = 50) | 400 → −15,4; 550 → −21,6; 700 → −28,2 |
| Actuador (Case) | guía de la cremallera de y = −10,5 a 49,4; canal centrado en x = 213,7, z = 24–33,5 |
| Cremallera `09` | 126,5 mm (Race + 5 dientes). Sensor a 27 mm del extremo del carro |

**Holgura del barrido** (plan A, el más largo; el B tiene más):

| Posición | Carro – Case | Cremallera más allá de la guía | Cremallera – pared A |
|---|---|---|---|
| Orden 0 | 4,5 mm | 50 mm | 3,3 mm |
| 720 nm | 47 mm | 7,4 mm | 46 mm |

La cremallera nunca sale de la guía y el carro nunca toca el Case. Con la Race original de 110,8 mm esto era imposible: hacen falta al menos 114,6 mm. Verifiqué con el Case real que nada choca en todo el barrido de los dos planes, ni el disco en una vuelta completa.

**Solo plan B:** el foco se ajusta corriendo la base del actuador en sus ranuras (±10 mm). Así caben focales de **45,5 a 52,5 mm**; fuera de ese rango no cabe sin rediseñar.

## 3. Piezas impresas (`hardware/stl/`, PLA negro mate, capa de 0,2 mm, boquilla de 0,4 mm, ~132 g en total)

| STL | Qué hace | Impresión |
|---|---|---|
| `01_disco_carrusel` | 6 bolsillos de 12,9 mm a r = 25, puntos 1–6 grabados. Buje que entra sobre el piñón Ø13 del motor, con 2 prisioneros M3 a 90°. Bandera del ITR | Boca abajo |
| `02_soporte_motor_carrusel` | Funda cuadrada para el motor (que apoya en el piso). Placa arriba con 4 avellanados M3 a la cara del motor, hueco Ø34 para el resalte, salida de cables (lado −x) y 4 patas al piso | Boca abajo |
| `03_soporte_itr9608_carrusel` | ITR a r = 34 del eje del carrusel, opuesto a la cubeta 1 | Como está |
| `04_carcasa_led_referencia` | Placa contra la pared (plantilla para taladrar Ø10 en el eje), rebaje para las cuchillas, LED atrás y rieles del TSL2561 de referencia | Placa sobre la cama |
| `05_tapa_carcasa_led` | Tapa con salida de cable | Boca abajo |
| `06_base_actuador_con_itr` | Asiento del `Case.stl`, ranuras de ±10 mm (foco del plan B) e ITR del barrido en y = −19 | Como está |
| `07_carro_detector` | Manga sobre la punta de la cremallera (prisionero M3), bandera del ITR y portasensor que pasa 3 mm por encima del Case, con ranura del TSL2561 y rebaje de cuchillas | Manga hacia arriba |
| `08_porta_rejilla` | Disco que entra 3,5 mm en el PVC (Ø37,9) en lugar de la tapa negra, con ala Ø48 que apoya en el borde. Ventana vertical de 5 × 24 mm y rebaje de 20 × 28 × 0,4 mm donde se **pega la lámina de rejilla**, en la cara del lado del detector. Muesca arriba | Ala sobre la cama |
| `09_cremallera_larga` | La Race del thing 2543293 con 5 dientes más (módulo 1, mismo perfil) | Plana, como la original |
| `10_Case_actuador_2543293` | `Case.stl` del thing, sin cambios: cuerpo del actuador | Como la original |
| `11_pinon_13mm_M_2543293` | `13mm_M.stl` del thing, sin cambios: piñón del 28BYJ-48 | Como la original |

**Lámina de rejilla en la `08`:** córtala de 19,5 × 27,5 mm con las **líneas paralelas al lado largo** (mírala contra una lámpara: el arcoíris debe abrirse hacia los lados cortos). Pon pegamento solo en el borde del rebaje, lejos de la ventana, y no toques la zona de la ventana. Mete la `08` en el PVC con la muesca arriba: así la ventana y las líneas quedan verticales y el espectro se abre en horizontal. Si entra floja, una vuelta de cinta en el tapón; si entra dura, lija. Si el PVC no tiene la tapa negra ni la rejilla vieja, va igual.

Las `10` y `11` son copias exactas del thing 2543293. **`Race.stl` ya no se imprime**: la reemplaza la `09`.

**Fotointerruptores (ITR9608):** los motores paso a paso no saben dónde están al encender. Cada ITR da una posición de referencia (homing) cuando una bandera corta su haz: en el carrusel marca la cubeta 1 y en el barrido, el orden 0. Desde ahí se cuentan los pasos; al repetir el homing se detectan los pasos perdidos.

**Regenerar:** cambia los valores en [hardware/stl/generar_stl.py](../hardware/stl/generar_stl.py) y corre `python hardware/stl/generar_stl.py`. Se rehacen los STL y el `modelo3d.html`.

**Rendijas de 0,5 mm:** dos mitades de cuchilla pegadas en los rebajes. Usa como separador una galga de 0,5 mm o 5 hojas de papel de 80 g (~0,1 mm cada una). Retira el separador cuando seque el pegamento.

## 4. Motor del carrusel: QH4-4276 / STP-42D166

Datos de los vendedores: **híbrido de 1,8° (200 pasos/vuelta), bipolar de 4 hilos, 2,3 V y 0,7 A por fase**. Tus medidas: cuerpo de 41,6 × 41,6 × 33 mm, resalte Ø33 y piñón Ø13 que sobresale 15,32 mm. El diseño queda con el motor apoyado en el piso.

| Qué adecuar | Cómo |
|---|---|
| **Driver** | **A4988** (bipolar: el ULN2003 no sirve) |
| **Corriente** | Ajusta el Vref para 0,7 A o menos. **Calcúlalo tú** con la fórmula de "Current limiting" de la página del A4988 de Pololu o de la hoja de Allegro. Lee la resistencia de sensado de tu placa (R050, R100 o R200). Alimenta VMOT con los 12 V: el driver recorta la corriente |
| **Pasos** | **Predice:** ¿cuántos pasos hay entre cubetas? ¿Sale un número entero con paso completo, o con micropaso? Decide qué haces con el resto. En un híbrido el micropaso sí es repetible |
| **En reposo** | Prueba si el disco se queda quieto con EN = 1. Si se mueve, déjalo habilitado con la corriente baja |
| **Piñón** | Se deja puesto: el disco entra sobre él (Ø13,3) y lo aprietan 2 prisioneros M3 |
| **Tornillos** | 4 M3 × 6 avellanados en la cara del motor |

**¿Batería pegada al carrusel?** No hace falta. El driver necesita de todos modos las señales del STM32 y la tierra común, y la batería se gastaría con las bobinas. El adaptador de 12 V 2 A alimenta todo.

## 5. Materiales

| Estado | Ítems |
|---|---|
| **Tienes** | Caja de MDF, piezas amarilla y naranja, rejilla en el PVC, lupa Ø40 (plan B), TSL2561, 28BYJ-48 de 5 V con ULN2003 (barrido), motor STP-42D166, OLED 1,3" (SH1106), Nucleo-F411RE, ESP32 DevKit V4, cubetas |
| **Compras (I+D)** | Segundo TSL2561, A4988, adaptador de 12 V, LEDs de 10 mm, LM317 ×2 (LED y 5 V del 28BYJ-48), 2N2222, ITR9608 ×3: ~39.000 COP (COMPRA §1) |
| **Ferretería** | M3 × 10 y × 16 con tuercas (~14), 4 M3 × 6 avellanados, 3 prisioneros M3 × 5, cuchillas, pintura o cartulina negra mate |
| **Laboratorio** | Colorantes (E133, E102, E129), agua destilada, jeringas |

Medidas que usé de hojas de datos o vendedores: GY-2561 de **19 × 14 mm**; ITR9608 de **13 × 6 × 10 mm** (bolsillo con 0,4 mm de holgura); motor según la tabla del §4.

## 6. Dudas abiertas

Confirmadas el 12-dic (coinciden con lo supuesto): agujeros del motor a 31 mm, resalte de 1,5 mm, ventana de 5 mm y diámetro interior del PVC de 38,2 mm.

1. **Líneas de la rejilla verticales:** el espectro tiene que abrirse en horizontal (ver la nota de la `08` en §3).
2. **El agujero central de la cara frontal** está ~11 mm fuera del eje. Taladra uno nuevo de Ø10 usando la carcasa del LED como plantilla.
3. **Taller 5:** ¿acepta la detección digital (TSL2561)? Lo analógico queda en la fuente de corriente del LED (LM317). Confírmalo con el profesor.
