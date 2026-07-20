#include "BleMidiFootController.h"

NimBLEUUID BleMidiFootController::midiServiceUuid_("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
NimBLEUUID BleMidiFootController::midiCharacteristicUuid_("7772E5DB-3868-4112-A1A9-F2669D106BF3");
BleMidiFootController* BleMidiFootController::instance_ = nullptr;

void BleMidiFootController::begin(ProgramChangeCallback callback, void* userData) {
    callback_ = callback;
    userData_ = userData;
    instance_ = this;

    NimBLEDevice::init("TONEX Commander");
    NimBLEDevice::setPower(9);
    startScan();
}

void BleMidiFootController::loop() {
    if (shouldConnect_) {
        shouldConnect_ = false;

        // Da tiempo al controlador BLE para cerrar completamente el escaneo
        // antes de iniciar el enlace con el FootCtrl.
        delay(350);

        if (!connectDevice()) {
            cleanupClient();
            delay(500);
            startScan();
        }
    }

    if (!connected_ &&
        !shouldConnect_ &&
        millis() - lastScanAt_ > 10000 &&
        !NimBLEDevice::getScan()->isScanning()) {
        startScan();
    }
}

void BleMidiFootController::startScan() {
    if (connected_ || shouldConnect_) return;

    NimBLEScan* scan = NimBLEDevice::getScan();
    if (scan->isScanning()) return;

    lastScanAt_ = millis();
    scan->setScanCallbacks(this, false);
    scan->setActiveScan(true);
    scan->setInterval(96);
    scan->setWindow(80);
    scan->start(0, false, true);

    Serial.println("[BLE] Buscando controlador BLE MIDI...");
}

void BleMidiFootController::onResult(const NimBLEAdvertisedDevice* advertisedDevice) {
    if (connected_ || shouldConnect_) return;

    const bool isMidi = advertisedDevice->isAdvertisingService(midiServiceUuid_);
    const String name = advertisedDevice->getName().c_str();
    const bool likelyFootController =
        name.indexOf("Chocolate") >= 0 ||
        name.indexOf("FootCtrl") >= 0 ||
        name.indexOf("M-VAVE") >= 0;

    if (!isMidi && !likelyFootController) return;

    Serial.printf(
        "[BLE] Encontrado: %s | %s | RSSI: %d | MIDI: %s | Conectable: %s\n",
        name.length() ? name.c_str() : "(sin nombre)",
        advertisedDevice->getAddress().toString().c_str(),
        advertisedDevice->getRSSI(),
        isMidi ? "sí" : "no",
        advertisedDevice->isConnectable() ? "sí" : "no"
    );

    // Ignora paquetes de anuncio que no permiten conexión. El mismo equipo
    // normalmente enviará enseguida otro anuncio conectable o scan response.
    if (!advertisedDevice->isConnectable()) return;

    delete device_;
    device_ = new NimBLEAdvertisedDevice(*advertisedDevice);

    NimBLEDevice::getScan()->stop();
    shouldConnect_ = true;
}

void BleMidiFootController::onScanEnd(const NimBLEScanResults&, int) {
    if (!connected_ && !shouldConnect_) lastScanAt_ = millis();
}

bool BleMidiFootController::connectDevice() {
    if (!device_) return false;

    cleanupClient();
    client_ = NimBLEDevice::createClient();
    if (!client_) {
        Serial.println("[BLE] No se pudo crear el cliente BLE");
        return false;
    }

    client_->setClientCallbacks(this, false);
    client_->setConnectRetries(7);
    client_->setConnectTimeout(15000);

    Serial.printf(
        "[BLE] Conectando a %s...\n",
        device_->getAddress().toString().c_str()
    );

    // Desactivamos el intercambio automático de MTU durante el establecimiento.
    // Algunos controladores MIDI económicos aceptan mejor la conexión básica y
    // permiten descubrir/activar notificaciones inmediatamente después.
    if (!client_->connect(device_, true, false, false)) {
        Serial.println("[BLE] No se pudo establecer el enlace; se reintentará");
        return false;
    }

    NimBLERemoteService* service = client_->getService(midiServiceUuid_);
    if (!service) {
        Serial.println("[BLE] El dispositivo no expone el servicio BLE MIDI");
        client_->disconnect();
        return false;
    }

    NimBLERemoteCharacteristic* characteristic =
        service->getCharacteristic(midiCharacteristicUuid_);

    if (!characteristic) {
        Serial.println("[BLE] No se encontró la característica BLE MIDI");
        client_->disconnect();
        return false;
    }

    if (!characteristic->canNotify()) {
        Serial.println("[BLE] La característica MIDI no permite notificaciones");
        client_->disconnect();
        return false;
    }

    if (!characteristic->subscribe(true, notifyCallback)) {
        Serial.println("[BLE] No se pudieron activar las notificaciones MIDI");
        client_->disconnect();
        return false;
    }

    connected_ = true;
    Serial.println("[BLE] Controlador BLE MIDI conectado");
    return true;
}

void BleMidiFootController::cleanupClient() {
    connected_ = false;

    if (!client_) return;

    if (client_->isConnected()) client_->disconnect();
    NimBLEDevice::deleteClient(client_);
    client_ = nullptr;
}

void BleMidiFootController::onConnect(NimBLEClient*) {
    Serial.println("[BLE] Enlace de radio establecido");
}

void BleMidiFootController::onDisconnect(NimBLEClient*, int reason) {
    connected_ = false;
    client_ = nullptr; // NimBLE conserva/elimina el objeto fuera del callback.

    Serial.printf("[BLE] Controlador desconectado; motivo: %d\n", reason);

    if (!shouldConnect_) {
        lastScanAt_ = millis() - 10000;
    }
}

void BleMidiFootController::notifyCallback(
    NimBLERemoteCharacteristic*,
    uint8_t* data,
    size_t length,
    bool
) {
    if (instance_) instance_->parseMidi(data, length);
}

void BleMidiFootController::parseMidi(const uint8_t* data, size_t length) {
    uint8_t runningStatus = 0;

    for (size_t i = 0; i < length; ++i) {
        const uint8_t value = data[i];

        // Los bytes de timestamp BLE MIDI tienen el bit 7 activo. Los estados
        // MIDI también, por lo que solo conservamos estados de canal conocidos.
        if ((value & 0xF0) == 0xC0) {
            runningStatus = value;
            continue;
        }

        if ((value & 0x80) != 0) continue; // timestamp u otro estado

        if ((runningStatus & 0xF0) == 0xC0) {
            const uint8_t program = value & 0x7F;
            Serial.printf("[BLE] Program Change: %u\n", program);
            if (callback_) callback_(program, userData_);
            runningStatus = 0;
        }
    }
}
