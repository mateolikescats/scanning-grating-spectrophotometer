# ESP32 + app del celular: operar el espectrofotómetro por MQTT

El ESP32 es a la vez **broker MQTT**, **servidor de la app** y **punto de acceso Wi-Fi**. No hay broker externo. Si lo unes a una red con internet, comparte ese internet con su red propia.

```
celular (app, MQTT por WebSocket :81) ──┐
PC / LabVIEW / MQTT Explorer (:1883) ───┼──► ESP32 (broker MQTT + app web) ──UART2──► Nucleo
                                        │       red propia «Espectro-XXXX», 192.168.4.1
```

| Pieza | Dónde |
|---|---|
| Firmware del ESP32 (PlatformIO, Arduino-ESP32 3.x, PicoMQTT) | `firmware/esp32/` |
| Claves (no van al repositorio) | `firmware/esp32/secrets.h` (plantilla: `secrets.example.h`) |
| App web (se embebe en el firmware al compilar) | `app/` |

**Servicios del ESP32**

| Puerto | Qué |
|---|---|
| 80 | La app (`/`) y la configuración de Wi-Fi (`/wifi`) |
| 1883 | Broker MQTT (TCP), con usuario y clave `BROKER_USER` / `BROKER_PASS` |
| 81 | El mismo broker por WebSocket (lo usa la app) |

**Tópicos** (base `espectro`):

| Tópico | Quién publica | Contenido |
|---|---|---|
| `espectro/cmd` | app / cliente | Un comando de la Nucleo (`HOME`, `CAR 2`, `ABS`, `SCAN 400 700 10`…). Especiales: `STOP` (detiene un SCAN), `ESP INFO`, `ESP WIFIRESET`, `ESP REINICIAR` |
| `espectro/resp` | ESP32 | Cada línea de la Nucleo (`OK …`, `ERR …`, `D,λ,S,R`) y el eco `> comando` |
| `espectro/estado` | ESP32 | `online` cada 5 s (latido) |

## 1. Cableado

| ESP32 DevKitC V4 | Nucleo |
|---|---|
| GPIO16 (RX2) | PC6 (TX de USART6), J6-2 |
| GPIO17 (TX2) | PC7 (RX de USART6), J6-3 |
| GND | GND (J6-4) |
| 5V | LM2596 a 5,0 V (**nunca a la vez que el USB del ESP32**) |

## 2. Claves, compilación y carga

1. Copia `firmware/esp32/secrets.example.h` como `secrets.h` (ya hay una copia) y cambia `AP_PASS` (clave de la red del ESP32, mínimo 8 caracteres) y `BROKER_PASS` (clave del broker).
2. Compila (PlatformIO está instalado pero no en el PATH). La compilación copia la carpeta `app/` dentro del firmware:

```powershell
cd firmware\esp32
```

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run
```

3. Carga: **desconecta el cable de 5 V del LM2596**, conecta el ESP32 por USB y usa su puerto (COM15 en este PC; COM20 es la Nucleo):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -t upload --upload-port COM15
```

4. Monitor serie (lo que escribas también va a la Nucleo):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor --port COM15
```

Si cambias algo en `app/`, vuelve a compilar y cargar.

## 3. Conectarse desde el celular

**Opción A, red del ESP32 (siempre funciona, sin internet):**
1. En el celular, conéctate a la red **`Espectro-XXXX`** con la clave `AP_PASS`. Si Android pregunta, elige «Mantener conexión».
2. Abre Chrome en **http://192.168.4.1**.
3. Usuario y contraseña = `BROKER_USER` / `BROKER_PASS` → **Conectar**. Las insignias *broker* y *equipo* se ponen verdes.
4. Para tenerla como app: menú ⋮ → **Agregar a la pantalla principal**.

**Darle internet al ESP32 (recomendado):** desde la red del ESP32, abre **http://192.168.4.1/wifi**, elige una red con internet (o el hotspot de otro celular), escribe la clave y guarda. Desde ahí el ESP32 **comparte ese internet** con quien esté en `Espectro-XXXX`: el celular sigue conectado al equipo en 192.168.4.1 y además navega normal. Si se cae esa red, la red propia sigue funcionando sin internet.

**Opción B, en la misma red Wi-Fi que el ESP32:**
1. Configura la red como en el párrafo anterior. La red propia sigue activa.
2. Recarga `/wifi` a los 15 s: muestra la IP que recibió el ESP32.
3. En el celular, ya en esa red, abre `http://<esa IP>` (o `http://espectro.local`, si el celular lo resuelve).
4. Sirve una red **2,4 GHz WPA2 personal** o el **hotspot de un celular**. Las redes con página de login o con usuario (eduroam) no funcionan.
5. Para olvidar la red: botón en `/wifi`, comando `ESP WIFIRESET` o **BOOT** 3 s.

**Desde un PC** (por ejemplo MQTT Explorer o LabVIEW): host = IP del ESP32, puerto 1883, usuario y clave del broker; publica en `espectro/cmd` y suscríbete a `espectro/resp`.

La copia de la app en GitHub Pages (`https://mateolikescats.github.io/scanning-grating-spectrophotometer/app/`) solo sirve para el **modo demo**: una página HTTPS no puede hablar con el broker local sin cifrado.

## 4. Uso de la app (muestra por muestra)

| Paso | Comandos | Qué ves |
|---|---|---|
| 1. Preparar | `HOME`, luego `STATUS`. Opcional `LAMBDA nm` | Resultado del homing y λ actual |
| 2. Oscuridad | `DARK` | D y D_R |
| 3. Blanco | `CAR n` → `BLANK` (cubeta 1 por defecto) | S₀, R₀ y aviso si satura |
| 4. Muestras | por cada cubeta marcada: `CAR n` → `ABS` | A de cada cubeta; nombres editables (P1…M2) |
| 5. Espectro (opcional) | `CAR n` → `SCAN a b p` del blanco y luego de la muestra; **Detener** envía `STOP` | Gráfica de A(λ) (o cuentas S y R) en vivo |

El **historial** queda guardado en el celular; **Exportar CSV** baja las medidas (λ, A, S, R, D, S₀, R₀) y **Exportar espectro** el barrido. La **consola** envía cualquier comando. **Modo demo** simula el equipo para practicar.

## 5. Seguridad

- La red del ESP32 es WPA2 con `AP_PASS`, y el broker pide usuario y clave.
- En la opción B, el tráfico MQTT dentro de esa red va sin cifrar: úsala en una red de confianza (el hotspot propio).
- `secrets.h` no se sube al repositorio.

## 6. Problemas comunes

| Síntoma | Causa probable |
|---|---|
| «Usuario o contraseña del broker incorrectos» | `BROKER_USER` / `BROKER_PASS` de `secrets.h` |
| «Sin conexión con el equipo» | El celular no está en la red del ESP32 (o se pasó a datos móviles), o la IP es otra |
| *broker* verde, *equipo* gris | El ESP32 no envía latido: reinícialo |
| Comandos sin respuesta (tiempo agotado) | RX/TX cruzados al revés o sin GND común; `ESP INFO` responde aunque falte la Nucleo |
| Un SCAN se cortó solo | Cualquier comando enviado durante un SCAN lo detiene (así funciona la Nucleo) |
| El ESP32 se reinicia al encender el Wi-Fi («Brownout») | Poca corriente por USB: otro cable o puerto, o el LM2596 |
