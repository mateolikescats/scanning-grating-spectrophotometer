# Proyecto Instrumentación Virtual + Taller 5: contexto a 10-dic-2026

> Fuentes: la conversación «Espectrofotometría: tres opciones de proyecto» (30-oct → 12-nov), el `.tex` final del anteproyecto (recuperado del respaldo) y las sesiones de Claude de este computador.
> **No hay registro de avances del proyecto entre el 12-nov y hoy.** Lo que hayas hecho en ese tiempo (compras, pruebas, montaje) no aparece en ningún chat.

Archivos en esta carpeta:
- `historial/conversacion_completa_espectrofotometria.md`: toda la conversación, legible.
- `../informe/anteproyecto/anteproyecto_fotometro.tex`: versión final del anteproyecto (2-nov). No compila tal cual porque necesita `figuras/escudo_unal.png` (está en `Virtual/preinforme_1/figuras`).
- `img/foto_montaje_2026-11-12_1.webp`: foto de la caja del monitor.

---

## 1. Requisitos de cada materia (lo que dijiste el 30-oct)

| | Taller 5 (Microcontroladores y Electrónica Digital) | Instrumentación Virtual |
|---|---|---|
| Hardware obligatorio | STM32 (Nucleo-F411RE) + **actuador** + **display** | Conexión **inalámbrica** (ESP32 DevKit V4, aunque no es obligatorio) |
| Cómo evalúan | Que el equipo **funcione según el objetivo inicial** | **Medidas de error y características estáticas y dinámicas** del sistema de medición; cuentan control e instrumentación |
| Pedido del profesor | Actuadores que calibren el montaje de fotometría/espectrofotometría con **≥3 patrones** y midan **2 muestras más**, todo automatizado desde celular o computador. El 12-nov pidió además **otros dos colorantes**. | |

Otros datos: trabajas con Viena Catalina Cortecero (tú haces la mayor parte), presupuesto de ~200k COP o más, tienes acceso a impresora 3D y CNC, la entrega es a inicios o mediados de diciembre y el anteproyecto se entregó solo para Instrumentación Virtual.

---

## 2. Cómo fue cambiando la propuesta

| Etapa | Fecha | Qué se proponía | Estado |
|---|---|---|---|
| **Opción A** (recomendada al principio) | antes del 30-oct | Fotómetro con varios LEDs y detección *lock-in* (PWM + ADC/DMA), TIA propio, Peltier con PID, ESP32 con dashboard | Descartada: la cambiaste por algo más cercano a un espectrómetro |
| **Opción B** | 30/31-oct | Espectrómetro con CCD lineal **TCD1304DG**: rendija, rejilla, lentes, halógena y calibración con las líneas de un bombillo fluorescente | Te atrajo por la complejidad y por el CV. Se pasó a **extensión opcional** por el riesgo de la óptica |
| **Opción C** | — | Monocromador con rejilla girada por un motor paso a paso | Descartada en su momento por la mecánica y la calibración |
| **Anteproyecto entregado** | 1–2-nov | **Fotómetro automatizado**: carrusel de 6 posiciones (NEMA 17 + A4988 + fotointerruptor de origen), apertura con servo SG90, LED rojo de ~625 nm, OPT101, OLED, ESP32 por Wi-Fi, colorante E133. El CCD queda como «posible generalización» | Es el compromiso formal |
| **Cambio del 12-nov** | 12-nov | Usar la **caja que ya armó el monitor**: linterna del celular → rejilla de difracción → lente → **detector móvil sobre cremallera** controlado por el STM32. La cubeta va **antes de la rejilla**, no en los 5 cm entre el lente y el sensor. Son **3 colorantes** con picos separados | Último punto conocido. Quedaron preguntas abiertas (ver §5) |

**Lo importante del cambio del 12-nov:** el montaje del monitor es, en esencia, la **opción C** (barrido mecánico del espectro), pero con la mecánica ya hecha. Pasas de medir a **una** longitud de onda (LED rojo) a **barrer el espectro** con el detector. Por eso los 3 colorantes tienen sentido: demuestran que el equipo separa longitudes de onda.

---

## 3. Diferencias entre el anteproyecto y el montaje del 12-nov

| Elemento | Anteproyecto (2-nov) | Montaje del monitor (12-nov) | Qué tienes que decidir |
|---|---|---|---|
| Fuente de luz | LED rojo de 5 mm, ~625 nm | Linterna del celular (LED blanco) | Su brillo cambia al calentarse: medir el blanco **justo antes** de cada muestra |
| Selección de λ | Fija (la del LED) | Rejilla + lente + **posición del detector** | Calibrar posición → λ, por ejemplo con un fluorescente, láseres o LEDs conocidos |
| Actuador principal | Carrusel de 6 cubetas con NEMA 17 | **Detector móvil sobre cremallera** (el motor ya está en la caja) | ¿Basta como «actuador que calibra», o hace falta también mover las muestras? |
| Cambio de muestras | Automático, con el carrusel | No definido. Claude sugirió una **corredera o un carrusel pequeño** frente a la entrada | Es lo que más pesa en el requisito del profesor («automatizado») |
| Ajuste de luz | Servo con apertura variable | No previsto | Probablemente sobra: se ajusta con el tiempo de integración o la ganancia |
| Detector | OPT101 | El que trae el carro de la cremallera (sin identificar en la foto) | Identificarlo y saber su salida (analógica o digital) |
| Colorantes | Solo E133 | **E133 (~630 nm), E129 (~504 nm), E102 (~427 nm)**. Valores aproximados, por verificar | Comprar colorantes de **un solo número E**. El LED blanco tiene una caída cerca de 480–500 nm |
| Cubetas | Poliestireno de 10 mm, carrusel de 6 | Portacubetas impreso (12,5 × 12,5 mm por fuera) con abertura de ~8 mm, opaco, con tapa y tope fijo | Si están **rayadas**: cara y orientación fijas, blanco por cubeta y descartar las que se desvíen |
| Objetivo general | «Sistema fotométrico automatizado, calibrado mediante actuadores y operado de forma inalámbrica…» | Sigue sirviendo si se lee «fotométrico» en sentido amplio | Taller 5 evalúa contra el objetivo inicial: **escribir en el informe qué cambió y por qué** |
| Objetivos específicos 1 y 2 | Carrusel de 6 posiciones y servo de apertura | No coinciden con la caja | Reformularlos o justificar el cambio de forma explícita |
| Objetivos 3–6 | Detección, secuencia en el STM32 con display, interfaz en el ESP32, caracterización | Se mantienen | — |

---

## 4. Materiales: qué se sabe

| Ítem | Estado según los chats |
|---|---|
| Nucleo-F411RE, ESP32 DevKit V4 | Los tienes |
| TCD1304DG (YT Electronics, AliExpress, ~76.500 COP con envío; llegada estimada 13–25-nov) | Dijiste «a pesar de que compre el de YT electronics», así que **probablemente está comprado**. ¿Llegó? |
| Lista de tiendas colombianas (motor 17HD48002-22B, A4988, SG90, ITR9608, LED, OPT101, OLED, fuente de 12 V/3 A, XL4005) | Cotizados el 2-nov (~157k sin cubetas ni envío). **No consta que se hayan comprado** |
| Cubetas | Las tienes, pero algunas están rayadas (12-nov). Opción de compra: Kartell PS en Norquímicos, caja de 100 |
| Caja del monitor (MDF, tubo de entrada azul, placa amarilla en L, base azul, cremallera amarilla con motor y carro sensor, PCB verde) | Disponible. **Te encargas tú** de conseguir las partes que faltan |
| Colorantes E133 / E129 / E102 | Por comprar |
| Datasheet del motor 17HD48002-22B | Estaba en `~/Documents/Virtual/proyecto` (Linux). Datos: 3,06 V, 1,7 A, 1,8°/paso. **No está en este computador** |

Material reutilizable de este semestre (en este computador):
- **`Documents/Virtual` (repo `esp32-virtual-instrumentation`)**: firmware del ESP32 con PlatformIO y paneles en Python/Tkinter y LabVIEW por serial (prácticas 1–3, FSM). Sirve de base para la interfaz inalámbrica y el registro de datos.
- **`stm32-course-mquicenoz` (WSL)**: tu forma de trabajo en registros/CMSIS, con timers, PWM, captura, EXTI y display de 7 segmentos, y el examen de interrupciones/DMA (30-nov). Sirve de base para el paso a paso del motor, el ADC con DMA y el display.
- **Preinforme 1 y preinforme 2**: plantilla LaTeX con los colores de la UNAL (la misma del anteproyecto).

---

## 5. Preguntas que quedaron abiertas el 12-nov

1. **Orden real del montaje:** ¿la luz entra por el tubo azul, pasa por la rejilla y luego por el lente? ¿Qué son la **pieza amarilla en L** y la **base azul del centro**? (En la foto, la placa en L parece el soporte de la rejilla o la rendija, y la base azul el del lente; **por confirmar**.)
2. **Pregunta de tutor:** ¿qué le pasaría al espectro si la cubeta fuera entre el lente y el sensor? Piensa en el ancho del abanico frente a la ventana de la cubeta y en las paredes no perpendiculares.
3. **Pregunta de tutor:** si el blanco se mide en la cubeta A y la muestra en la B, que está rayada, ¿la concentración sale más alta o más baja? ¿Y si usas la misma cubeta en la misma posición?
4. **Pregunta de tutor:** con la caída del LED blanco cerca de 480–500 nm, ¿cuál de los tres colorantes esperas que dé la medida más ruidosa?

---

## 6. Lo que hay que definir antes de empezar la semana

Estas decisiones cambian el plan de los 7 días:
- **¿Qué pasó entre el 12-nov y hoy?** Compras que llegaron (¿TCD1304?), pruebas con la caja, qué hizo Viena.
- **Fecha exacta de entrega** de cada materia y si hay informe o sustentación.
- **¿Cómo cambian las muestras?** Corredera o carrusel motorizado, o carga manual. El requisito del profesor apunta a lo motorizado.
- **Detector:** el del carro de la caja, el OPT101 o el TCD1304. Los tres llevan a firmware y caracterización muy distintos.
- **Interfaz inalámbrica:** página web en el ESP32 o reutilizar el panel Python/LabVIEW de las prácticas, ahora por Wi-Fi.
