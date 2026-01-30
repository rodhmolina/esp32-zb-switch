# esp32-zb-switch
ESP32 Zigbee switch control.

## Descripción
Este proyecto implementa un dispositivo final Zigbee (End Device) compatible con Zigbee Home Automation.
El dispositivo expone un cluster On/Off para controlar una salida digital del ESP32-C3.

## Hardware
- ESP32-C3
- Salida digital en `GPIO4` (ajustable en `main/main.c`).
- Botón BOOT (`GPIO9`) usado para iniciar la sincronización Zigbee.

## Notas
- El endpoint Zigbee usa el perfil HA y el dispositivo tipo *On/Off Light*.
- La salida se actualiza al recibir comandos On/Off desde la red Zigbee.
- El modo de sincronización (network steering) solo se inicia al presionar el botón BOOT.
