#ifndef BLE_MIDI_CLIENT_H
#define BLE_MIDI_CLIENT_H

#include <Arduino.h>
#include <NimBLEDevice.h>

class BleMidiClient :
    public NimBLEScanCallbacks,
    public NimBLEClientCallbacks
{
public:
    BleMidiClient();

    void begin();
    void loop();

private:
    //------------------------------------------------------------
    // FootCtrl BLE
    //------------------------------------------------------------

    static constexpr const char* DEVICE_NAME = "FootCtrl";

    static NimBLEUUID SERVICE_UUID;
    static NimBLEUUID WRITE_UUID;
    static NimBLEUUID NOTIFY_UUID;

    //------------------------------------------------------------
    // Objetos BLE
    //------------------------------------------------------------

    NimBLEAdvertisedDevice* m_device = nullptr;
    NimBLEClient* m_client = nullptr;

    NimBLERemoteService* m_service = nullptr;

    NimBLERemoteCharacteristic* m_write = nullptr;
    NimBLERemoteCharacteristic* m_notify = nullptr;

    //------------------------------------------------------------
    // Estado
    //------------------------------------------------------------

    bool m_connected = false;
    bool m_shouldConnect = false;
    bool m_shouldScan = false;

    //------------------------------------------------------------
    // Métodos internos
    //------------------------------------------------------------

    void startScan();
    bool connectToServer();
    void resetRemoteObjects();

    //------------------------------------------------------------
    // Callback de AE42
    //------------------------------------------------------------

    static void notifyCallback(
        NimBLERemoteCharacteristic* characteristic,
        uint8_t* data,
        size_t length,
        bool isNotify
    );

    //------------------------------------------------------------
    // NimBLEScanCallbacks
    //------------------------------------------------------------

    void onDiscovered(
        const NimBLEAdvertisedDevice* advertisedDevice
    ) override;

    void onResult(
        const NimBLEAdvertisedDevice* advertisedDevice
    ) override;

    void onScanEnd(
        const NimBLEScanResults& results,
        int reason
    ) override;

    //------------------------------------------------------------
    // NimBLEClientCallbacks
    //------------------------------------------------------------

    void onConnect(
        NimBLEClient* client
    ) override;

    void onDisconnect(
        NimBLEClient* client,
        int reason
    ) override;
};

#endif