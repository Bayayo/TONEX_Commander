#include "UsbHostManager.h"

#include <cstring>

#include "esp_err.h"
#include "esp_intr_alloc.h"

UsbHostManager::UsbHostManager()
    : started_(false),
      tonexConnected_(false),
      clientHandle_(nullptr),
      tonexDeviceHandle_(nullptr),
      daemonTaskHandle_(nullptr),
      clientTaskHandle_(nullptr)
{
}

bool UsbHostManager::begin()
{
    if (started_)
    {
        Serial.println("[USB] USB Host ya estaba inicializado.");
        return true;
    }

    Serial.println("[USB] Inicializando USB Host...");

    usb_host_config_t hostConfiguration;
    std::memset(&hostConfiguration, 0, sizeof(hostConfiguration));

    /*
     * false:
     * La librería configura automáticamente el PHY USB interno
     * del ESP32-S3.
     */
    hostConfiguration.skip_phy_setup = false;

    /*
     * Nivel de interrupción apropiado para el controlador USB Host.
     */
    hostConfiguration.intr_flags = ESP_INTR_FLAG_LEVEL1;

    const esp_err_t installResult =
        usb_host_install(&hostConfiguration);

    if (installResult != ESP_OK)
    {
        Serial.printf(
            "[USB] ERROR: usb_host_install() fallo: %s (0x%X)\n",
            espErrorToString(installResult),
            static_cast<unsigned int>(installResult)
        );

        return false;
    }

    Serial.println("[USB] Libreria USB Host instalada.");

    usb_host_client_config_t clientConfiguration;
    std::memset(&clientConfiguration, 0, sizeof(clientConfiguration));

    clientConfiguration.is_synchronous = false;
    clientConfiguration.max_num_event_msg = 5;

    clientConfiguration.async.client_event_callback =
        &UsbHostManager::clientEventCallback;

    clientConfiguration.async.callback_arg = this;

    const esp_err_t clientRegisterResult =
        usb_host_client_register(
            &clientConfiguration,
            &clientHandle_
        );

    if (clientRegisterResult != ESP_OK)
    {
        Serial.printf(
            "[USB] ERROR: usb_host_client_register() fallo: %s (0x%X)\n",
            espErrorToString(clientRegisterResult),
            static_cast<unsigned int>(clientRegisterResult)
        );

        usb_host_uninstall();
        clientHandle_ = nullptr;

        return false;
    }

    Serial.println("[USB] Cliente USB registrado.");

    BaseType_t taskResult = xTaskCreate(
        &UsbHostManager::daemonTaskEntry,
        "UsbHostDaemon",
        DAEMON_TASK_STACK_SIZE,
        this,
        DAEMON_TASK_PRIORITY,
        &daemonTaskHandle_
    );

    if (taskResult != pdPASS)
    {
        Serial.println(
            "[USB] ERROR: No se pudo crear la tarea UsbHostDaemon."
        );

        usb_host_client_deregister(clientHandle_);
        usb_host_uninstall();

        clientHandle_ = nullptr;
        daemonTaskHandle_ = nullptr;

        return false;
    }

    taskResult = xTaskCreate(
        &UsbHostManager::clientTaskEntry,
        "UsbHostClient",
        CLIENT_TASK_STACK_SIZE,
        this,
        CLIENT_TASK_PRIORITY,
        &clientTaskHandle_
    );

    if (taskResult != pdPASS)
    {
        Serial.println(
            "[USB] ERROR: No se pudo crear la tarea UsbHostClient."
        );

        if (daemonTaskHandle_ != nullptr)
        {
            vTaskDelete(daemonTaskHandle_);
            daemonTaskHandle_ = nullptr;
        }

        usb_host_client_deregister(clientHandle_);
        usb_host_uninstall();

        clientHandle_ = nullptr;
        clientTaskHandle_ = nullptr;

        return false;
    }

    started_ = true;

    Serial.println("[USB] USB Host iniciado correctamente.");
    Serial.println("[USB] Esperando dispositivos...");

    return true;
}

bool UsbHostManager::isStarted() const
{
    return started_;
}

bool UsbHostManager::isTonexConnected() const
{
    return tonexConnected_;
}

void UsbHostManager::daemonTaskEntry(void* argument)
{
    UsbHostManager* manager =
        static_cast<UsbHostManager*>(argument);

    if (manager == nullptr)
    {
        vTaskDelete(nullptr);
        return;
    }

    manager->daemonTask();
}

void UsbHostManager::clientTaskEntry(void* argument)
{
    UsbHostManager* manager =
        static_cast<UsbHostManager*>(argument);

    if (manager == nullptr)
    {
        vTaskDelete(nullptr);
        return;
    }

    manager->clientTask();
}

void UsbHostManager::daemonTask()
{
    Serial.println("[USB] Tarea daemon iniciada.");

    while (true)
    {
        uint32_t eventFlags = 0;

        const esp_err_t result =
            usb_host_lib_handle_events(
                portMAX_DELAY,
                &eventFlags
            );

        if (result != ESP_OK)
        {
            Serial.printf(
                "[USB] ERROR daemon: %s (0x%X)\n",
                espErrorToString(result),
                static_cast<unsigned int>(result)
            );

            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void UsbHostManager::clientTask()
{
    Serial.println("[USB] Tarea cliente iniciada.");

    while (true)
    {
        const esp_err_t result =
            usb_host_client_handle_events(
                clientHandle_,
                portMAX_DELAY
            );

        if (result != ESP_OK)
        {
            Serial.printf(
                "[USB] ERROR cliente: %s (0x%X)\n",
                espErrorToString(result),
                static_cast<unsigned int>(result)
            );

            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void UsbHostManager::clientEventCallback(
    const usb_host_client_event_msg_t* eventMessage,
    void* callbackArgument
)
{
    if (eventMessage == nullptr || callbackArgument == nullptr)
    {
        return;
    }

    UsbHostManager* manager =
        static_cast<UsbHostManager*>(callbackArgument);

    switch (eventMessage->event)
    {
        case USB_HOST_CLIENT_EVENT_NEW_DEV:
            manager->handleNewDevice(
                eventMessage->new_dev.address
            );
            break;

        case USB_HOST_CLIENT_EVENT_DEV_GONE:
            manager->handleDeviceGone(
                eventMessage->dev_gone.dev_hdl
            );
            break;

        default:
            Serial.printf(
                "[USB] Evento desconocido: %d\n",
                static_cast<int>(eventMessage->event)
            );
            break;
    }
}

void UsbHostManager::handleNewDevice(uint8_t deviceAddress)
{
    Serial.println();
    Serial.println("--------------------------------");
    Serial.println("[USB] Nuevo dispositivo detectado");
    Serial.printf("[USB] Direccion USB: %u\n", deviceAddress);

    usb_device_handle_t deviceHandle = nullptr;

    const esp_err_t openResult =
        usb_host_device_open(
            clientHandle_,
            deviceAddress,
            &deviceHandle
        );

    if (openResult != ESP_OK)
    {
        Serial.printf(
            "[USB] ERROR: No se pudo abrir el dispositivo: %s (0x%X)\n",
            espErrorToString(openResult),
            static_cast<unsigned int>(openResult)
        );

        Serial.println("--------------------------------");
        return;
    }

    const usb_device_desc_t* descriptor = nullptr;

    const esp_err_t descriptorResult =
        usb_host_get_device_descriptor(
            deviceHandle,
            &descriptor
        );

    if (descriptorResult != ESP_OK || descriptor == nullptr)
    {
        Serial.printf(
            "[USB] ERROR: No se pudo leer el descriptor: %s (0x%X)\n",
            espErrorToString(descriptorResult),
            static_cast<unsigned int>(descriptorResult)
        );

        closeDevice(deviceHandle);

        Serial.println("--------------------------------");
        return;
    }

    printDeviceDescriptor(descriptor);

    const bool isTonexOne =
        descriptor->idVendor == TONEX_VENDOR_ID &&
        descriptor->idProduct == TONEX_PRODUCT_ID;

    if (!isTonexOne)
    {
        Serial.println(
            "[USB] El dispositivo no es un TONEX ONE."
        );

        /*
         * En v0.1.0 los dispositivos que no sean TONEX ONE
         * no necesitan permanecer abiertos.
         */
        closeDevice(deviceHandle);

        Serial.println("--------------------------------");
        return;
    }

    if (tonexDeviceHandle_ != nullptr)
    {
        Serial.println(
            "[TONEX] Ya existe un TONEX ONE registrado."
        );

        closeDevice(deviceHandle);

        Serial.println("--------------------------------");
        return;
    }

    tonexDeviceHandle_ = deviceHandle;
    tonexConnected_ = true;

    Serial.println();
    Serial.println("[TONEX] ================================");
    Serial.println("[TONEX] TONEX ONE DETECTADO");
    Serial.println("[TONEX] Estado: conectado");
    Serial.println("[TONEX] ================================");
    Serial.println("--------------------------------");
}

void UsbHostManager::handleDeviceGone(
    usb_device_handle_t deviceHandle
)
{
    Serial.println();
    Serial.println("--------------------------------");
    Serial.println("[USB] Dispositivo desconectado.");

    if (deviceHandle == tonexDeviceHandle_)
    {
        tonexConnected_ = false;

        Serial.println("[TONEX] TONEX ONE desconectado.");

        /*
         * El dispositivo ya desapareció físicamente, pero debemos
         * cerrar el handle mantenido por nuestro cliente.
         */
        closeDevice(tonexDeviceHandle_);
        tonexDeviceHandle_ = nullptr;
    }
    else
    {
        /*
         * Por seguridad, si el cliente todavía conserva un handle
         * diferente, también intentamos cerrarlo.
         */
        closeDevice(deviceHandle);
    }

    Serial.println("[USB] Esperando dispositivos...");
    Serial.println("--------------------------------");
}

void UsbHostManager::printDeviceDescriptor(
    const usb_device_desc_t* descriptor
) const
{
    if (descriptor == nullptr)
    {
        return;
    }

    Serial.printf(
        "[USB] VID: 0x%04X\n",
        descriptor->idVendor
    );

    Serial.printf(
        "[USB] PID: 0x%04X\n",
        descriptor->idProduct
    );

    Serial.printf(
        "[USB] USB version: 0x%04X\n",
        descriptor->bcdUSB
    );

    Serial.printf(
        "[USB] Clase: 0x%02X\n",
        descriptor->bDeviceClass
    );

    Serial.printf(
        "[USB] Subclase: 0x%02X\n",
        descriptor->bDeviceSubClass
    );

    Serial.printf(
        "[USB] Protocolo: 0x%02X\n",
        descriptor->bDeviceProtocol
    );

    Serial.printf(
        "[USB] EP0 max packet: %u bytes\n",
        descriptor->bMaxPacketSize0
    );

    Serial.printf(
        "[USB] Configuraciones: %u\n",
        descriptor->bNumConfigurations
    );
}

void UsbHostManager::closeDevice(
    usb_device_handle_t deviceHandle
)
{
    if (deviceHandle == nullptr || clientHandle_ == nullptr)
    {
        return;
    }

    const esp_err_t closeResult =
        usb_host_device_close(
            clientHandle_,
            deviceHandle
        );

    if (closeResult != ESP_OK)
    {
        Serial.printf(
            "[USB] Advertencia: usb_host_device_close() fallo: "
            "%s (0x%X)\n",
            espErrorToString(closeResult),
            static_cast<unsigned int>(closeResult)
        );
    }
}

const char* UsbHostManager::espErrorToString(esp_err_t error)
{
    return esp_err_to_name(error);
}