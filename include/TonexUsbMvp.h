#pragma once

#include <Arduino.h>
#include "usb/usb_host.h"

class TonexUsbMvp {
public:
    bool begin();
    void loop();
    bool ready() const { return ready_; }
    bool connected() const { return connected_; }
    void requestPreset(uint8_t preset);

private:
    static constexpr uint16_t VID = 0x1963;
    static constexpr uint16_t PID = 0x00D1;
    static constexpr uint8_t INTERFACE_NUMBER = 0;
    static constexpr uint8_t EP_OUT = 0x07;
    static constexpr uint8_t EP_IN = 0x87;
    static constexpr size_t RX_TRANSFER_SIZE = 8192;
    static constexpr size_t TX_TRANSFER_SIZE = 512;
    static constexpr size_t STATE_MAX = 512;

    usb_host_client_handle_t client_ = nullptr;
    usb_device_handle_t device_ = nullptr;
    usb_transfer_t* rxTransfer_ = nullptr;
    usb_transfer_t* txTransfer_ = nullptr;
    SemaphoreHandle_t txDone_ = nullptr;
    TaskHandle_t daemonTask_ = nullptr;
    TaskHandle_t clientTask_ = nullptr;

    volatile bool connected_ = false;
    volatile bool ready_ = false;
    volatile int pendingPreset_ = -1;
    bool helloSent_ = false;
    uint32_t connectedAt_ = 0;

    uint8_t state_[STATE_MAX] = {};
    uint16_t stateLength_ = 0;
    uint8_t currentSlot_ = 0;

    uint8_t rxAssembly_[RX_TRANSFER_SIZE] = {};
    size_t rxAssemblyLength_ = 0;

    static void daemonTaskEntry(void* arg);
    static void clientTaskEntry(void* arg);
    static void clientEventCallback(const usb_host_client_event_msg_t* eventMsg, void* arg);
    static void rxTransferCallback(usb_transfer_t* transfer);
    static void txTransferCallback(usb_transfer_t* transfer);

    void daemonTaskLoop();
    void clientTaskLoop();
    void onNewDevice(uint8_t address);
    void onDeviceGone(usb_device_handle_t handle);
    bool openTonex(uint8_t address);
    void closeTonex();
    bool submitRx();
    bool sendRaw(const uint8_t* data, size_t length);
    bool sendFramed(const uint8_t* payload, size_t length);
    void consumeRx(const uint8_t* data, size_t length);
    void processFrame(const uint8_t* frame, size_t length);
    bool sendHello();
    bool requestState();
    bool setPreset(uint8_t preset);

    static uint16_t crc16(const uint8_t* data, size_t length);
    static size_t addFraming(const uint8_t* input, size_t length, uint8_t* output, size_t capacity);
    static bool removeFraming(const uint8_t* input, size_t length, uint8_t* output, size_t capacity, size_t& outLength);
    static uint16_t parseValue(const uint8_t* data, size_t length, size_t& index);
};
