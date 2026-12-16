# Scanning grating spectrophotometer

Espectrofotómetro VIS de barrido con rejilla de difracción de transmisión (500 l/mm). El detector TSL2561 se mueve sobre una cremallera; las cubetas cambian en un carrusel automático. Hay un segundo TSL2561 de referencia para corregir la deriva del LED.

Proyecto de **Taller 5** (STM32 Nucleo-F411RE: actuadores, display) e **Instrumentación Virtual** (ESP32: interfaz inalámbrica y caracterización). Universidad Nacional de Colombia, 2026-2.

Camino óptico (plan A): LED blanco de 10 mm → rendija de 0,5 mm → cubeta (carrusel de 6) → ventana de 5 mm y rejilla (pieza `08`) → rendija de 0,5 mm + TSL2561 sobre la cremallera.

## Estructura

| Carpeta | Contenido |
|---|---|
| [firmware/stm32](firmware/stm32) | Firmware de la Nucleo-F411RE (registros/CMSIS): relojes, USART, I2C, motores, homing, OLED |
| [firmware/esp32](firmware/esp32) | Puente UART ↔ Wi-Fi (PlatformIO) |
| [protocolo.md](protocolo.md) | Comandos y formato de datos que comparten el STM32 y el ESP32, más notas de firmware |
| [hardware](hardware) | STL, su generador paramétrico, el modelo 3D (`modelo3d.html`) y el diagrama de conexiones |
| [docs](docs) | Diseño y materiales, compra y montaje, mapa de pines, plan y estado del proyecto |
| [datos](datos) | CSV de barridos, calibración y caracterización |
| [informe](informe) | Informe en LaTeX y el anteproyecto |

## Regenerar

```bash
python -m pip install numpy manifold3d
python hardware/stl/generar_stl.py                                   # STL + hardware/modelo3d.html
python hardware/generar_diagrama.py hardware/diagrama_conexiones.svg  # diagrama de conexiones
```

`hardware/stl/thing_2543293/` tiene `Race.stl` y `Case.stl` del actuador para 28BYJ-48 de Thingiverse (thing 2543293). Las piezas `10` y `11` son copias sin cambios de ese thing; la `09` es su cremallera alargada.

## Estado

Ver [docs/PLAN_ESTADO.md](docs/PLAN_ESTADO.md). Presentación de Taller V: jueves 17 o viernes 18-dic-2026; Instrumentación Virtual: 16-dic (por confirmar).
