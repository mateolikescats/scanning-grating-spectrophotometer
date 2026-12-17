// Copia este archivo como secrets.h (en esta misma carpeta) y llena tus datos.
// secrets.h está en .gitignore: nunca lo subas al repositorio.
#pragma once

// Broker MQTT (HiveMQ Cloud): "Cluster URL" de la consola, sin "https://".
#define MQTT_HOST "xxxxxxxxxxxxxxxxxxxxxxxx.s1.eu.hivemq.cloud"
#define MQTT_PORT 8883                 // MQTT sobre TLS
#define MQTT_USER "esp32-espectro"     // credencial creada en "Access Management"
#define MQTT_PASS "cambia-esta-clave"

// Tópico base: el ESP32 usa <base>/cmd, <base>/resp y <base>/estado.
// Debe ser igual al que pongas en la app.
#define MQTT_BASE "espectro"

// Clave del punto de acceso "Espectro-XXXX" que abre el portal de Wi-Fi (mínimo 8 caracteres).
#define AP_PASS "espectro123"
