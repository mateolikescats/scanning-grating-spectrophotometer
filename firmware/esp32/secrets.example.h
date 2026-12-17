// Copia este archivo como secrets.h (en esta misma carpeta) y cambia las claves.
// secrets.h está en .gitignore: nunca lo subas al repositorio.
#pragma once

// Red propia del ESP32 "Espectro-XXXX" (siempre activa, IP 192.168.4.1). Mínimo 8 caracteres.
#define AP_PASS "espectro123"

// Usuario y clave del broker MQTT del ESP32 (los pide la app y cualquier cliente MQTT).
#define BROKER_USER "espectro"
#define BROKER_PASS "cambia-esta-clave"

// Tópico base: <base>/cmd, <base>/resp y <base>/estado.
#define MQTT_BASE "espectro"
