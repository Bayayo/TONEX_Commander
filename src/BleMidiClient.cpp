#include "BleMidiClient.h"
#include <NimBLEDevice.h>

bool BleMidiClient::begin()
{
    Serial.println("[CLIENT] Inicializando cliente BLE...");

    scanner = NimBLEDevice::getScan();

    if (scanner == nullptr)
    {
        Serial.println("[CLIENT] Error obteniendo scanner.");
        return false;
    }

    scanner->setActiveScan(true);
    scanner->setInterval(100);
    scanner->setWindow(80);

    Serial.println("[CLIENT] Scanner listo.");

    return true;
}

void BleMidiClient::scan()
{
    Serial.println("[CLIENT] Escaneando...");

    scanner->clearResults();

    bool ok = scanner->start(5000, false);

    Serial.print("[CLIENT] start() devolvió: ");
    Serial.println(ok ? "true" : "false");
}