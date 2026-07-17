#include "BleMidiServer.h"

// UUID oficial del Servicio BLE MIDI
static const char* MIDI_SERVICE_UUID =
    "03B80E5A-EDE8-4B33-A751-6CE34EC4C700";

// UUID oficial de la Characteristic BLE MIDI
static const char* MIDI_CHARACTERISTIC_UUID =
    "7772E5DB-3868-4112-A1A9-F2669D106BF3";

bool BleMidiServer::begin()
{
    Serial.println("[BLE] Inicializando...");

    NimBLEDevice::init("TONEX Commander");

    Serial.println("[BLE] NimBLE iniciado.");

    server = NimBLEDevice::createServer();

    if(server == nullptr)
    {
        Serial.println("[BLE] ERROR creando servidor.");
        return false;
    }

    Serial.println("[BLE] Servidor creado.");

    midiService = server->createService(MIDI_SERVICE_UUID);

    if(midiService == nullptr)
    {
        Serial.println("[BLE] ERROR creando servicio.");
        return false;
    }

    Serial.println("[BLE] Servicio MIDI creado.");

    midiCharacteristic =
        midiService->createCharacteristic(
            MIDI_CHARACTERISTIC_UUID,
            NIMBLE_PROPERTY::READ |
            NIMBLE_PROPERTY::WRITE |
            NIMBLE_PROPERTY::NOTIFY
        );

    if(midiCharacteristic == nullptr)
    {
        Serial.println("[BLE] ERROR creando Characteristic.");
        return false;
    }

    Serial.println("[BLE] Characteristic creada.");

    midiService->start();

    Serial.println("[BLE] Servicio iniciado.");

    NimBLEAdvertising* advertising =
        NimBLEDevice::getAdvertising();

    advertising->addServiceUUID(MIDI_SERVICE_UUID);

    advertising->setName("TONEX Commander");

    advertising->start();

    Serial.println("[BLE] Advertising iniciado.");

    Serial.println("[BLE] Listo.");

    return true;
}

bool BleMidiServer::isConnected()
{
    return connected;
}

void BleMidiServer::sendProgramChange(uint8_t program)
{
    // Lo implementaremos en el siguiente paso.
}