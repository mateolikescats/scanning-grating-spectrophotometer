# ESP32 + app del celular: operar el espectrofotómetro desde cualquier red

```
celular (app web)  ──wss:8884──►  broker MQTT (HiveMQ Cloud, TLS + usuario/clave)  ◄──mqtts:8883──  ESP32  ──UART2──  Nucleo
```

Ni el celular ni el ESP32 necesitan IP pública ni abrir puertos: los dos salen hacia el broker. Todo va cifrado (TLS) y con usuario y contraseña.

| Pieza | Dónde |
|---|---|
| Firmware del ESP32 (PlatformIO, Arduino-ESP32 3.x) | `firmware/esp32/` |
| Credenciales (no van al repositorio) | `firmware/esp32/secrets.h` (plantilla: `secrets.example.h`) |
| App web instalable (PWA) | `app/` |

**Tópicos** (base `espectro`, cámbiala en `secrets.h` y en la app a la vez):

| Tópico | Quién publica | Contenido |
|---|---|---|
| `espectro/cmd` | app | Un comando de la Nucleo (`HOME`, `CAR 2`, `ABS`, `SCAN 400 700 10`…). Especiales: `STOP` (detiene un SCAN), `ESP INFO`, `ESP WIFIRESET`, `ESP REINICIAR` |
| `espectro/resp` | ESP32 | Cada línea de la Nucleo (`OK …`, `ERR …`, `D,λ,S,R`) y el eco `> comando` |
| `espectro/estado` | ESP32 (retenido) | `online` / `offline` (testamento MQTT) |

## 1. Cableado

| ESP32 DevKitC V4 | Nucleo |
|---|---|
| GPIO16 (RX2) | PC6 (TX de USART6), J6-2 |
| GPIO17 (TX2) | PC7 (RX de USART6), J6-3 |
| GND | GND (J6-4) |
| 5V | LM2596 a 5,0 V (**nunca a la vez que el USB del ESP32**) |

## 2. Crear el broker (una vez, lo haces tú)

1. Entra a <https://console.hivemq.cloud> y crea una cuenta (plan **Serverless / Free**, no pide tarjeta).
2. **Create cluster** → Serverless (Free). Espera a que quede *Running*.
3. En el clúster, pestaña **Overview**, copia la **Cluster URL** (algo como `abc123….s1.eu.hivemq.cloud`). Verás los puertos: **8883** (MQTT TLS, el del ESP32) y **8884** (WebSocket TLS, el de la app).
4. Pestaña **Access Management** → **Credentials** → crea dos credenciales con permiso **Publish and Subscribe**:
   - `esp32-espectro` con una clave larga: va en `secrets.h`.
   - `app-espectro` con otra clave: la escribes en la app y es la que le das al profesor.
5. Después del curso, borra la credencial `app-espectro` y el acceso queda cerrado.

## 3. Credenciales y compilación del firmware

1. Copia `firmware/esp32/secrets.example.h` como `firmware/esp32/secrets.h` (ya existe una copia con datos de ejemplo) y llena `MQTT_HOST` (la Cluster URL, sin `https://`), `MQTT_USER`, `MQTT_PASS`. Cambia también `AP_PASS` (clave del portal de Wi-Fi, mínimo 8 caracteres). `secrets.h` está en `.gitignore`.
2. Compila (PlatformIO ya está instalado; no está en el PATH):

```powershell
cd firmware\esp32
```

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run
```

3. Para cargar: **desconecta el cable de 5 V del LM2596**, conecta el ESP32 por USB y busca su puerto (COM20 es la Nucleo, no es ese):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device list
```

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -t upload --upload-port COMx
```

4. Monitor serie (ver la conexión Wi-Fi y MQTT; lo que escribas ahí también va a la Nucleo):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor --port COMx
```

## 4. Configurar el Wi-Fi desde el celular (sin recompilar)

1. Enciende el ESP32. Si no tiene red guardada, o no logra conectarse en 20 s, abre su propio punto de acceso **`Espectro-XXXX`** (clave = `AP_PASS`).
2. Conéctate a esa red con el celular. Debe saltar la página de inicio de sesión; si no, abre `http://192.168.4.1`.
3. Elige la red, escribe la clave y toca **Guardar y conectar**. El ESP32 se reinicia y se conecta.
4. Usa una red **2,4 GHz WPA2 personal** o el **hotspot del celular**. Las redes con página de login o con usuario (eduroam) no funcionan.
5. Para cambiar de red: si la red guardada no aparece, el portal se abre solo. También puedes mantener **BOOT** presionado 3 s con el equipo andando, o enviar `ESP WIFIRESET` desde la consola de la app.

## 5. La app

**Probarla en el PC (sin equipo):**

```powershell
python -m http.server 8000 --directory app
```

Abre <http://localhost:8000> y toca **Modo demo**: un simulador responde como la Nucleo y nada sale a internet.

**Publicarla (para el celular):** la app necesita HTTPS. Con GitHub Pages del repo: *Settings → Pages → Deploy from a branch → `main` / `(root)`*. Queda en `https://mateolikescats.github.io/scanning-grating-spectrophotometer/app/`. En Pages del plan gratuito el repositorio debe ser público; la app no contiene credenciales. En el celular (Chrome): menú ⋮ → **Agregar a la pantalla principal**.

**Conectarse:** servidor = Cluster URL, puerto 8884, tópico `espectro`, usuario `app-espectro` y su clave. «Recordar» guarda la clave solo en ese celular. Las insignias de arriba muestran *broker* (la app está conectada) y *equipo* (el ESP32 está en línea).

**Flujo, muestra por muestra:**

| Paso | Comandos | Qué ves |
|---|---|---|
| 1. Preparar | `HOME`, luego `STATUS`. Opcional `LAMBDA nm` | Resultado del homing y λ actual |
| 2. Oscuridad | `DARK` | D y D_R |
| 3. Blanco | `CAR n` → `BLANK` (cubeta 1 por defecto) | S₀, R₀ y aviso si satura |
| 4. Muestras | por cada cubeta marcada: `CAR n` → `ABS` | A de cada cubeta; nombres editables (P1…M2) |
| 5. Espectro (opcional) | `CAR n` → `SCAN a b p` para el blanco y luego para la muestra; **Detener** envía `STOP` | Gráfica de A(λ) (o cuentas S y R) en vivo |

El **historial** queda guardado en el celular aunque cierres la app; **Exportar CSV** baja las medidas (λ, A, S, R, D, S₀, R₀) y **Exportar espectro** el barrido. La **consola** envía cualquier comando y muestra todas las líneas.

## 6. Problemas comunes

| Síntoma | Causa probable |
|---|---|
| App: «Usuario o contraseña incorrectos» | Credencial de la app mal escrita o borrada en HiveMQ |
| *broker* verde, *equipo* rojo | El ESP32 no está en línea: mira el monitor serie (`[wifi]` / `[mqtt]`) |
| Monitor: `[mqtt] rechazado` | `MQTT_USER`/`MQTT_PASS` de `secrets.h` |
| Monitor: `[mqtt] error de conexion` | `MQTT_HOST` mal copiado, o la red bloquea el puerto 8883 (prueba con el hotspot) |
| Comandos sin respuesta (tiempo agotado) | Cables RX/TX cruzados al revés o sin GND común; prueba `ESP INFO` (responde el ESP32 solo) y luego `STATUS` |
| Un SCAN se cortó solo | Cualquier comando enviado durante un SCAN lo detiene (así funciona la Nucleo); la app bloquea los botones mientras barre |
