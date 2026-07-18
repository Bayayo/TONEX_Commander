#pragma once

#include <Arduino.h>

#include "usb/usb_host.h"

/**
 * @brief Administra la detección de dispositivos USB.
 *
 * En la versión 0.1.0 esta clase únicamente:
 *
 * - Inicializa la librería USB Host del ESP32-S3.
 * - Detecta dispositivos USB conectados.
 * - Lee sus descriptores.
 * - Compara VID y PID.
 * - Identifica el TONEX ONE.
 * - Detecta su desconexión.
 *
 * Todavía no reclama interfaces ni realiza transferencias USB.
 */
class UsbHostManager
{
public:
    static constexpr uint16_t TONEX_VENDOR_ID = 0x1963;
    static constexpr uint16_t TONEX_PRODUCT_ID = 0x00D1;

    UsbHostManager();

    /**
     * @brief Inicializa el subsistema USB Host.
     *
     * @return true si la inicialización fue correcta.
     * @return false si ocurrió algún error.
     */
    bool begin();

    /**
     * @brief Indica si el USB Host fue inicializado.
     */
    bool isStarted() const;

    /**
     * @brief Indica si actualmente está conectado un TONEX ONE.
     */
    bool isTonexConnected() const;

private:
    static constexpr uint32_t DAEMON_TASK_STACK_SIZE = 4096;
    static constexpr uint32_t CLIENT_TASK_STACK_SIZE = 4096;

    static constexpr UBaseType_t DAEMON_TASK_PRIORITY = 2;
    static constexpr UBaseType_t CLIENT_TASK_PRIORITY = 3;

    bool started_;
    volatile bool tonexConnected_;

    usb_host_client_handle_t clientHandle_;
    usb_device_handle_t tonexDeviceHandle_;

    TaskHandle_t daemonTaskHandle_;
    TaskHandle_t clientTaskHandle_;

    static void daemonTaskEntry(void* argument);
    static void clientTaskEntry(void* argument);

    static void clientEventCallback(
        const usb_host_client_event_msg_t* eventMessage,
        void* callbackArgument
    );

    void daemonTask();
    void clientTask();

    void handleNewDevice(uint8_t deviceAddress);
    void handleDeviceGone(usb_device_handle_t deviceHandle);

    void printDeviceDescriptor(const usb_device_desc_t* descriptor) const;
    void closeDevice(usb_device_handle_t deviceHandle);

    static const char* espErrorToString(esp_err_t error);
};