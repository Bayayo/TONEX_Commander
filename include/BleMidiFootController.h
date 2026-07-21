#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>

class BleMidiFootController : public NimBLEScanCallbacks, public NimBLEClientCallbacks {
public:
    using ProgramChangeCallback = void (*)(uint8_t program, void* userData);

    void begin(ProgramChangeCallback callback, void* userData);
    void loop();
    bool connected() const { return connected_; }

private:
    static NimBLEUUID midiServiceUuid_;
    static NimBLEUUID midiCharacteristicUuid_;
    static BleMidiFootController* instance_;

    ProgramChangeCallback callback_ = nullptr;
    void* userData_ = nullptr;
    NimBLEAdvertisedDevice* device_ = nullptr;
    NimBLEClient* client_ = nullptr;
    bool shouldConnect_ = false;