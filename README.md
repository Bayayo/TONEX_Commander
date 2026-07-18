# TONEX Commander

Controlador BLE MIDI a USB para IK Multimedia TONEX ONE, basado en ESP32-S3.

---

## Versión actual

### v0.1.0 — Detección USB

Estado: En desarrollo

## Objetivo

Detectar físicamente el TONEX ONE mediante el controlador USB Host del ESP32-S3.

Identificadores esperados:

- Vendor ID: `0x1963`
- Product ID: `0x00D1`

## Funciones incluidas

- Inicialización de USB Host.
- Tarea daemon para procesar eventos globales USB.
- Registro de cliente USB.
- Detección de dispositivos conectados.
- Apertura temporal del dispositivo.
- Lectura del descriptor USB.
- Impresión de VID y PID.
- Identificación del TONEX ONE.
- Detección de desconexión.
- Reconexión automática.

## Fuera del alcance de v0.1.0

- Reclamar interfaces.
- Abrir endpoints.
- Transferencias de control.
- Transferencias Bulk.
- Protocolo propietario TONEX.
- Cambio de presets.
- Integración con BLE MIDI.

## Criterios de aceptación

La versión queda terminada cuando el monitor serial muestre:

```text
[USB] Nuevo dispositivo detectado
[USB] VID: 0x1963
[USB] PID: 0x00D1
[TONEX] TONEX ONE DETECTADO