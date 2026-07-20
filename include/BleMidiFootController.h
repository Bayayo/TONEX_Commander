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
    bool connected_ = false;
    uint32_t lastScanAt_ = 0;

    void startScan();
    bool connectDevice();
    void cleanupClient();
    void parseMidi(const uint8_t* data, size_t length);

    static void notifyCallback(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool);

    void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override;
    void onScanEnd(const NimBLEScanResults&, int) override;
    void onConnect(NimBLEClient*) override;
    void onDisconnect(NimBLEClient*, int) override;
};
