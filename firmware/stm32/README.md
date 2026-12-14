# Firmware STM32 (NUCLEO-F411RE)

Registros + CMSIS, sin HAL. Base de build copiada de `stm32-course-mquicenoz/week-11/Parcial` (STM32Cube for VS Code: CMake + Ninja). CMSIS está dentro de `Drivers/CMSIS` (solo los encabezados del F411), así que compila sin el repositorio de STM32Cube.

- **VS Code:** abre esta carpeta (`firmware/stm32`) con la extensión STM32Cube, igual que en el curso. Debug con "STM32Cube: Launch ST-Link GDB Server".
- **Terminal (WSL):**
  ```bash
  cmake --preset Debug && cmake --build --preset Debug    # build/Debug/spectro.elf
  ```
- **Módulos nuevos:** agrega cada `.c` en `target_sources` de `CMakeLists.txt` y su `.h` en `Core/Inc`.

Pines, relojes y AF: [../../docs/PINES_NUCLEO.md](../../docs/PINES_NUCLEO.md). Comandos: [../../protocolo.md](../../protocolo.md). Orden de los módulos: [../../docs/PLAN_ESTADO.md](../../docs/PLAN_ESTADO.md), fase 7.
