#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>

class BleMidiServer
{
public:

    bool begin();

    bool isConnected();

    void sendProgramChange(uint8_t program);

private:

    NimBLEServer* server = nullptr;

    NimBLEService* midiService = nullptr;

    NimBLECharacteristic* midiCharacteristic = nullptr;

    bool connected = false;
};