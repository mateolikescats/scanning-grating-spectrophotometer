# Cómo funcionan los motores

Idea común: se energizan bobinas en un orden fijo, el campo magnético salta de una posición a la siguiente y el rotor imantado lo sigue. **Cada salto es un paso.** No hay sensor de posición: el MCU sabe dónde está el eje porque cuenta los pasos que mandó. Por eso hace falta el homing con los ITR.

Diferencia: en el 28BYJ-48 la secuencia de bobinas la genera **el firmware**; en el STP-42D166 la genera **el A4988** y el firmware solo manda pulsos.

## 1. 28BYJ-48 (versión de 12 V, 114 Ω por fase) + ULN2003

- **Unipolar:** 2 bobinas con toma central → 5 cables. El **rojo es el común** y va a +12 V. Los otros 4 (A, B, C, D) son los extremos de las bobinas; una bobina se energiza cuando su extremo se conecta a GND.
- **ULN2003:** 7 Darlington que **conectan a GND**. IN*n* = 1 → la salida *n* va a tierra y circula corriente. No invierte la corriente: solo enciende o apaga cada mitad de bobina, y para eso basta un pin de 3,3 V. Trae diodos internos que absorben el pico inductivo de la bobina al apagarla.
- **Secuencia de medio paso** (hacia adelante gira en un sentido, hacia atrás en el otro):

| Estado | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| IN1 (A) | 1 | 1 | 0 | 0 | 0 | 0 | 0 | 1 |
| IN2 (B) | 0 | 1 | 1 | 1 | 0 | 0 | 0 | 0 |
| IN3 (C) | 0 | 0 | 0 | 1 | 1 | 1 | 0 | 0 |
| IN4 (D) | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 1 |

  Los estados con 2 bobinas encendidas dejan el campo entre polos: de ahí sale el medio paso.
- **Números:** rotor interno de 64 medios pasos por vuelta (5,625°); reductora de **1:63,68**, no 1:64 exacto → **≈ 4076 medios pasos** por vuelta del eje de salida.
- **Mm por paso de la cremallera:** se miden. Manda 4000 medios pasos, mide cuánto avanzó la cremallera y divide.
- **Velocidad = frecuencia de los pasos** (cada interrupción de TIM5 avanza un estado). Si es demasiado rápida, el motor zumba y no gira. Empezar con ~500 medios pasos/s.
- **Juego de la reductora (backlash):** al cambiar de sentido, los primeros pasos no mueven el eje. Llegar siempre a una λ desde el mismo lado.
- **En reposo, IN1–IN4 = 0.** La reductora sostiene la posición por fricción y el motor no se calienta.
- Se siente duro a mano y sin clics por la reductora. Es normal; no forzarlo.

## 2. STP-42D166 + A4988

- **Bipolar híbrido:** 2 bobinas (A y B) sin toma central, 4 cables. La corriente debe **circular en los dos sentidos** (un ULN2003 no lo puede hacer). Rotor de 50 dientes → **200 pasos por vuelta (1,8°)**. Sin reductora: a mano se sienten los clics (detent).
- **El A4988 hace tres cosas:**
  1. **Dos puentes H**, uno por bobina, para invertir la corriente.
  2. **Traductor:** cada **flanco de subida en STEP** avanza un (micro)paso, en el sentido de **DIR**.
  3. **Chopper:** alimenta 12 V a un motor de 2,3 V nominales, pero conmuta rápido y **limita la corriente** a I = Vref / (8·Rs). El Vref fija la fuerza y evita que se recaliente.
- **Micropaso:** la corriente se reparte como I_A = I·cos θ, I_B = I·sen θ, y el campo gira en saltos más pequeños.

| MS1–MS3 | Pasos por vuelta | Grados por pulso |
|---|---|---|
| Sueltos (paso completo) | 200 | 1,8° |
| Todos a 3V3 (1/16) | 3200 | 0,1125° |

- **EN activo en bajo:** 0 = energizado; 1 = bobinas sueltas y el carrusel queda libre.
- **SLEEP y RESET unidos:** el chip queda despierto. Si se duerme, esperar ~1 ms antes del primer pulso.
- **Tiempos:** STEP ≥ ~1 µs en alto y ≥ ~1 µs en bajo; DIR estable antes del flanco.
- **N pasos = N pulsos** de TIM2_CH3 en PB10, contados.
- **Velocidad = frecuencia de los pulsos.** El par baja con la velocidad: si arranca de golpe rápido, **pierde pasos**. Usar una rampa (empezar lento y acelerar). Para el carrusel, ~200–400 pulsos/s en paso completo arranca seguro.
- **Lazo abierto:** si se traba, el MCU no se entera. El homing con el ITR corrige ese error.
- **Pregunta para el firmware:** ¿200 / 6 o 3200 / 6 dan un número entero? Si no, ¿qué pasa si calculas cada cubeta desde el origen en lugar de sumar "un salto"? ¿Se acumula el error?

## 3. Resumen para la presentación

| | 28BYJ-48 | STP-42D166 |
|---|---|---|
| Tipo | Unipolar, imán permanente, con reductora | Bipolar híbrido, sin reductora |
| Driver | ULN2003: 4 interruptores a GND | A4988: 2 puentes H, traductor y chopper |
| Qué hace el firmware | Escribe los 4 pines según la tabla (TIM5) | Pulsos en STEP (TIM2), más DIR y EN |
| Pasos por vuelta | ≈ 4076 medios pasos | 200 (o 3200 a 1/16) |
| Corriente limitada por | La resistencia de la bobina (114 Ω a 12 V) | El chopper (Vref) |
| Referencia | ITR del barrido (orden 0) | ITR del carrusel (cubeta 1) |
