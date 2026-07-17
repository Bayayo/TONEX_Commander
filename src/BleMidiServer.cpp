#include <Arduino.h>

#include "BleMidiServer.h"

BleMidiServer::BleMidiServer()
{
    connected = false;
}

void BleMidiServer::begin()
{
    Serial.println();
    Serial.println("====================================");
    Serial.println("      BLE MIDI SERVER");
    Serial.println("====================================");

    Serial.print("Estado de conexion: ");

    if (connected)
    {
        Serial.println("Conectado");
    }
    else
    {
        Serial.println("Desconectado");
    }

    Serial.println();
    Serial.println("Servidor listo.");
}