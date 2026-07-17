#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>

class BleMidiClient
{
public:

    bool begin();

    void scan();

private:

    NimBLEScan* scanner = nullptr;
};