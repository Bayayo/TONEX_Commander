#include "BleMidiClient.h"

//------------------------------------------------------------
// UUID del FootCtrl
//------------------------------------------------------------

NimBLEUUID BleMidiClient::SERVICE_UUID(
    "0000AE40-0000-1000-8000-00805F9B34FB"
);

NimBLEUUID BleMidiClient::WRITE_UUID(
    "0000AE41-0000-1000-8000-00805F9B34FB"
);

NimBLEUUID BleMidiClient::NOTIFY_UUID(
    "0000AE42-0000-1000-8000-00805F9B34FB"
);

//------------------------------------------------------------
// Constructor
//------------------------------------------------------------

BleMidiClient::BleMidiClient()
{
}

//------------------------------------------------------------
// Inicialización
//------------------------------------------------------------

void BleMidiClient::begin()
{
    Serial.println();
    Serial.println("========================================");
    Serial.println("       FOOTCTRL BLE CLIENT");
    Serial.println("========================================");

    NimBLEDevice::init("");

    // Potencia máxima de transmisión.
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);

    startScan();
}

//------------------------------------------------------------
// Loop principal
//------------------------------------------------------------

void BleMidiClient::loop()
{
    // La conexión se realiza fuera del callback del escáner.
    if (m_shouldConnect)
    {
        m_shouldConnect = false;

        if (!connectToServer())
        {
            Serial.println("FootCtrl connection failed.");

            if (!m_connected)
            {
                m_shouldScan = true;
            }
        }
    }

    // El escaneo también se inicia fuera de los callbacks BLE.
    if (m_shouldScan && !m_connected && !m_shouldConnect)
    {
        m_shouldScan = false;
        startScan();
    }
}

//------------------------------------------------------------
// Iniciar escaneo
//------------------------------------------------------------

void BleMidiClient::startScan()
{
    if (m_connected || m_shouldConnect)
    {
        return;
    }

    Serial.println();
    Serial.println("Starting BLE scan...");

    NimBLEScan* scan = NimBLEDevice::getScan();

    scan->setScanCallbacks(this);

    // Escaneo activo para solicitar Scan Response.
    scan->setActiveScan(true);

    // Valores utilizados previamente y compatibles con NimBLE.
    scan->setInterval(45);
    scan->setWindow(15);

    // 0 = escaneo continuo.
    scan->start(0);
}

//------------------------------------------------------------
// Limpiar referencias remotas
//------------------------------------------------------------

void BleMidiClient::resetRemoteObjects()
{
    m_service = nullptr;
    m_write = nullptr;
    m_notify = nullptr;
}

//------------------------------------------------------------
// Dispositivo descubierto
//------------------------------------------------------------

void BleMidiClient::onDiscovered(
    const NimBLEAdvertisedDevice* device)
{
    if (device == nullptr)
    {
        return;
    }

    if (device->haveName())
    {
        Serial.print("Discovered: ");
        Serial.println(device->getName().c_str());
    }
}

//------------------------------------------------------------
// Resultado del escaneo
//------------------------------------------------------------

void BleMidiClient::onResult(
    const NimBLEAdvertisedDevice* device)
{
    if (device == nullptr)
    {
        return;
    }

    // El FootCtrl no anuncia necesariamente el servicio AE40.
    // Por eso se identifica principalmente por nombre.
    if (!device->haveName())
    {
        return;
    }

    const std::string name = device->getName();

    if (name != DEVICE_NAME)
    {
        return;
    }

    Serial.println();
    Serial.println("========================================");
    Serial.println("FOOTCTRL FOUND");
    Serial.println("========================================");

    Serial.print("Name    : ");
    Serial.println(name.c_str());

    Serial.print("Address : ");
    Serial.println(device->getAddress().toString().c_str());

    Serial.print("RSSI    : ");
    Serial.println(device->getRSSI());

    Serial.print("AE40 advertised: ");
    Serial.println(
        device->isAdvertisingService(SERVICE_UUID)
            ? "YES"
            : "NO"
    );

    // Evitar guardar más de una copia.
    if (m_device != nullptr)
    {
        delete m_device;
        m_device = nullptr;
    }

    m_device = new NimBLEAdvertisedDevice(*device);

    if (m_device == nullptr)
    {
        Serial.println("Unable to copy advertised device.");
        return;
    }

    /*
     * Se activa primero la bandera y después se detiene el scan.
     * stop() puede provocar onScanEnd inmediatamente.
     */
    m_shouldConnect = true;

    NimBLEDevice::getScan()->stop();
}

//------------------------------------------------------------
// Conexión y descubrimiento GATT
//------------------------------------------------------------

bool BleMidiClient::connectToServer()
{
    if (m_device == nullptr)
    {
        Serial.println("No FootCtrl device stored.");
        return false;
    }

    resetRemoteObjects();

    /*
     * Si quedó un cliente anterior desconectado, se elimina antes
     * de crear el nuevo.
     */
    if (m_client != nullptr)
    {
        if (m_client->isConnected())
        {
            m_client->disconnect();
        }

        NimBLEDevice::deleteClient(m_client);
        m_client = nullptr;
    }

    Serial.println();
    Serial.println("Creating BLE client...");

    m_client = NimBLEDevice::createClient();

    if (m_client == nullptr)
    {
        Serial.println("Unable to create BLE client.");

        delete m_device;
        m_device = nullptr;

        return false;
    }

    m_client->setClientCallbacks(this, false);

    Serial.println("Connecting to FootCtrl...");

    if (!m_client->connect(m_device))
    {
        Serial.println("Connection failed.");

        NimBLEDevice::deleteClient(m_client);
        m_client = nullptr;

        delete m_device;
        m_device = nullptr;

        return false;
    }

    Serial.println("Physical BLE connection established.");

    //--------------------------------------------------------
    // Buscar servicio AE40
    //--------------------------------------------------------

    Serial.println("Discovering AE40 service...");

    m_service = m_client->getService(SERVICE_UUID);

    if (m_service == nullptr)
    {
        Serial.println("AE40 service not found.");
        m_client->disconnect();
        return false;
    }

    Serial.println("AE40 OK");

    //--------------------------------------------------------
    // Buscar característica AE41
    //--------------------------------------------------------

    Serial.println("Discovering AE41 characteristic...");

    m_write = m_service->getCharacteristic(WRITE_UUID);

    if (m_write == nullptr)
    {
        Serial.println("AE41 characteristic not found.");
        m_client->disconnect();
        return false;
    }

    Serial.println("AE41 OK");

    Serial.print("AE41 canWrite: ");
    Serial.println(m_write->canWrite() ? "YES" : "NO");

    Serial.print("AE41 canWriteNoResponse: ");
    Serial.println(
        m_write->canWriteNoResponse()
            ? "YES"
            : "NO"
    );

    //--------------------------------------------------------
    // Buscar característica AE42
    //--------------------------------------------------------

    Serial.println("Discovering AE42 characteristic...");

    m_notify = m_service->getCharacteristic(NOTIFY_UUID);

    if (m_notify == nullptr)
    {
        Serial.println("AE42 characteristic not found.");
        m_client->disconnect();
        return false;
    }

    Serial.println("AE42 OK");

    Serial.print("AE42 handle: ");
    Serial.println(m_notify->getHandle());

    Serial.print("AE42 canRead: ");
    Serial.println(m_notify->canRead() ? "YES" : "NO");

    Serial.print("AE42 canNotify: ");
    Serial.println(m_notify->canNotify() ? "YES" : "NO");

    Serial.print("AE42 canIndicate: ");
    Serial.println(m_notify->canIndicate() ? "YES" : "NO");

    //--------------------------------------------------------
    // Suscribirse a AE42
    //--------------------------------------------------------

    bool subscribed = false;

    if (m_notify->canNotify())
    {
        Serial.println("Subscribing to AE42 notifications...");

        subscribed = m_notify->subscribe(
            true,
            BleMidiClient::notifyCallback
        );
    }
    else if (m_notify->canIndicate())
    {
        Serial.println("Subscribing to AE42 indications...");

        subscribed = m_notify->subscribe(
            false,
            BleMidiClient::notifyCallback
        );
    }
    else
    {
        Serial.println(
            "AE42 does not support Notify or Indicate."
        );

        m_client->disconnect();
        return false;
    }

    Serial.print("Subscribe: ");
    Serial.println(subscribed ? "OK" : "FAILED");

    if (!subscribed)
    {
        m_client->disconnect();
        return false;
    }

    //--------------------------------------------------------
    // Conexión lista
    //--------------------------------------------------------

    m_connected = true;

    delete m_device;
    m_device = nullptr;

    Serial.println();
    Serial.println("========================================");
    Serial.println("FOOTCTRL READY");
    Serial.println("Press A, B, C or D");
    Serial.println("========================================");

    return true;
}

//------------------------------------------------------------
// Notificación recibida desde AE42
//------------------------------------------------------------

void BleMidiClient::notifyCallback(
    NimBLERemoteCharacteristic* characteristic,
    uint8_t* data,
    size_t length,
    bool isNotify)
{
    Serial.println();
    Serial.println("========================================");
    Serial.println("FOOTCTRL EVENT");
    Serial.println("========================================");

    if (characteristic != nullptr)
    {
        Serial.print("UUID   : ");
        Serial.println(
            characteristic->getUUID().toString().c_str()
        );
    }

    Serial.print("Type   : ");
    Serial.println(isNotify ? "NOTIFY" : "INDICATE");

    Serial.print("Length : ");
    Serial.println(length);

    Serial.print("HEX    : ");

    for (size_t i = 0; i < length; ++i)
    {
        Serial.printf("%02X ", data[i]);
    }

    Serial.println();

    Serial.print("DEC    : ");

    for (size_t i = 0; i < length; ++i)
    {
        Serial.printf("%u ", data[i]);
    }

    Serial.println();

    Serial.print("ASCII  : ");

    for (size_t i = 0; i < length; ++i)
    {
        const char value = static_cast<char>(data[i]);

        if (value >= 32 && value <= 126)
        {
            Serial.print(value);
        }
        else
        {
            Serial.print('.');
        }
    }

    Serial.println();
    Serial.println("========================================");
}

//------------------------------------------------------------
// Cliente conectado
//------------------------------------------------------------

void BleMidiClient::onConnect(
    NimBLEClient* client)
{
    (void)client;

    Serial.println();
    Serial.println("========================================");
    Serial.println("BLE LINK CONNECTED");
    Serial.println("========================================");

    /*
     * No se realiza la suscripción aquí.
     * En este punto todavía no se han obtenido AE40/AE41/AE42.
     */
}

//------------------------------------------------------------
// Cliente desconectado
//------------------------------------------------------------

void BleMidiClient::onDisconnect(
    NimBLEClient* client,
    int reason)
{
    (void)client;

    Serial.println();
    Serial.println("========================================");
    Serial.println("FOOTCTRL DISCONNECTED");
    Serial.println("========================================");

    Serial.print("Reason: ");
    Serial.println(reason);

    m_connected = false;
    m_shouldConnect = false;

    resetRemoteObjects();

    /*
     * No iniciamos el escaneo directamente desde el callback.
     * loop() lo hará de forma segura.
     */
    m_shouldScan = true;
}

//------------------------------------------------------------
// Fin del escaneo
//------------------------------------------------------------

void BleMidiClient::onScanEnd(
    const NimBLEScanResults& results,
    int reason)
{
    Serial.println();
    Serial.println("BLE scan stopped.");

    Serial.print("Devices found: ");
    Serial.println(results.getCount());

    Serial.print("Reason: ");
    Serial.println(reason);

    /*
     * Si se detuvo porque encontramos el FootCtrl,
     * loop() iniciará la conexión.
     */
    if (m_shouldConnect || m_connected)
    {
        return;
    }

    // Si terminó por otra razón, volver a escanear.
    m_shouldScan = true;
}