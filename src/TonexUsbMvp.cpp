#include "TonexUsbMvp.h"

#include <cstring>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_intr_alloc.h"

namespace {
constexpr uint8_t HELLO[] = {0xb9,0x03,0x00,0x82,0x04,0x00,0x80,0x0b,0x01,0xb9,0x02,0x02,0x0b};
constexpr uint8_t GET_STATE[] = {0xb9,0x03,0x00,0x82,0x06,0x00,0x80,0x0b,0x03,0xb9,0x02,0x81,0x06,0x03,0x0b};
constexpr uint16_t OFFSET_STOMP_MODE = 19;
constexpr uint16_t OFFSET_DIRECT_MONITOR_FROM_END = 7;
constexpr uint16_t OFFSET_CURRENT_SLOT_FROM_END = 11;
constexpr uint16_t OFFSET_BYPASS_FROM_END = 12;
constexpr uint16_t OFFSET_SLOT_C_FROM_END = 14;
constexpr uint16_t OFFSET_SLOT_B_FROM_END = 16;
constexpr uint16_t OFFSET_SLOT_A_FROM_END = 18;
}

bool TonexUsbMvp::begin() {
    txDone_ = xSemaphoreCreateBinary();
    if (!txDone_) return false;

    usb_host_config_t hostConfig = {};
    hostConfig.skip_phy_setup = false;
    hostConfig.intr_flags = ESP_INTR_FLAG_LEVEL1;
    esp_err_t err = usb_host_install(&hostConfig);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        Serial.printf("[USB] usb_host_install fallo: %s\n", esp_err_to_name(err));
        return false;
    }

    if (xTaskCreatePinnedToCore(daemonTaskEntry, "usb_daemon", 4096, this, 2, &daemonTask_, 0) != pdPASS) return false;
    if (xTaskCreatePinnedToCore(clientTaskEntry, "usb_client", 6144, this, 3, &clientTask_, 1) != pdPASS) return false;
    Serial.println("[USB] Host iniciado");
    return true;
}

void TonexUsbMvp::loop() {
    if (connected_ && !helloSent_ && millis() - connectedAt_ > 400) {
        helloSent_ = sendHello();
    }

    int preset = pendingPreset_;
    if (preset >= 0 && ready_) {
        pendingPreset_ = -1;
        setPreset(static_cast<uint8_t>(preset));
    }
}

void TonexUsbMvp::requestPreset(uint8_t preset) {
    if (preset > 19) preset = 19;
    pendingPreset_ = preset;
    Serial.printf("[TONEX] Preset solicitado: %u\n", preset + 1);
}

void TonexUsbMvp::daemonTaskEntry(void* arg) { static_cast<TonexUsbMvp*>(arg)->daemonTaskLoop(); }
void TonexUsbMvp::clientTaskEntry(void* arg) { static_cast<TonexUsbMvp*>(arg)->clientTaskLoop(); }

void TonexUsbMvp::daemonTaskLoop() {
    while (true) {
        uint32_t flags = 0;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
        if (flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
    }
}

void TonexUsbMvp::clientTaskLoop() {
    usb_host_client_config_t config = {};
    config.is_synchronous = false;
    config.max_num_event_msg = 8;
    config.async.client_event_callback = clientEventCallback;
    config.async.callback_arg = this;

    esp_err_t err = usb_host_client_register(&config, &client_);
    if (err != ESP_OK) {
        Serial.printf("[USB] Registro de cliente fallo: %s\n", esp_err_to_name(err));
        vTaskDelete(nullptr);
    }

    Serial.println("[USB] Esperando TONEX ONE...");
    while (true) usb_host_client_handle_events(client_, portMAX_DELAY);
}

void TonexUsbMvp::clientEventCallback(const usb_host_client_event_msg_t* eventMsg, void* arg) {
    auto* self = static_cast<TonexUsbMvp*>(arg);
    if (eventMsg->event == USB_HOST_CLIENT_EVENT_NEW_DEV) self->onNewDevice(eventMsg->new_dev.address);
    else if (eventMsg->event == USB_HOST_CLIENT_EVENT_DEV_GONE) self->onDeviceGone(eventMsg->dev_gone.dev_hdl);
}

void TonexUsbMvp::onNewDevice(uint8_t address) {
    if (device_) return;
    openTonex(address);
}

bool TonexUsbMvp::openTonex(uint8_t address) {
    usb_device_handle_t candidate = nullptr;
    esp_err_t err = usb_host_device_open(client_, address, &candidate);
    if (err != ESP_OK) return false;

    const usb_device_desc_t* descriptor = nullptr;
    err = usb_host_get_device_descriptor(candidate, &descriptor);
    if (err != ESP_OK || !descriptor) {
        usb_host_device_close(client_, candidate);
        return false;
    }

    Serial.printf("[USB] Dispositivo VID=%04X PID=%04X\n", descriptor->idVendor, descriptor->idProduct);
    if (descriptor->idVendor != VID || descriptor->idProduct != PID) {
        usb_host_device_close(client_, candidate);
        return false;
    }

    const usb_config_desc_t* configDesc = nullptr;
    if (usb_host_get_active_config_descriptor(candidate, &configDesc) == ESP_OK && configDesc) {
        int offset = 0;
        const usb_standard_desc_t* desc = reinterpret_cast<const usb_standard_desc_t*>(configDesc);
        while (desc) {
            if (desc->bDescriptorType == USB_B_DESCRIPTOR_TYPE_ENDPOINT) {
                auto* ep = const_cast<usb_ep_desc_t*>(reinterpret_cast<const usb_ep_desc_t*>(desc));
                if ((ep->bEndpointAddress == EP_IN || ep->bEndpointAddress == EP_OUT) && ep->wMaxPacketSize > 64) {
                    ep->wMaxPacketSize = 64;
                }
            }
            desc = usb_parse_next_descriptor(desc, configDesc->wTotalLength, &offset);
        }
    }

    err = usb_host_interface_claim(client_, candidate, INTERFACE_NUMBER, 0);
    if (err != ESP_OK) {
        Serial.printf("[USB] No se pudo reclamar interfaz 0: %s\n", esp_err_to_name(err));
        usb_host_device_close(client_, candidate);
        return false;
    }

    device_ = candidate;
    connected_ = true;
    ready_ = false;
    helloSent_ = false;
    stateLength_ = 0;
    rxAssemblyLength_ = 0;
    connectedAt_ = millis();

    if (usb_host_transfer_alloc(RX_TRANSFER_SIZE, 0, &rxTransfer_) != ESP_OK ||
        usb_host_transfer_alloc(TX_TRANSFER_SIZE, 0, &txTransfer_) != ESP_OK) {
        closeTonex();
        return false;
    }

    rxTransfer_->device_handle = device_;
    rxTransfer_->bEndpointAddress = EP_IN;
    rxTransfer_->callback = rxTransferCallback;
    rxTransfer_->context = this;
    rxTransfer_->num_bytes = RX_TRANSFER_SIZE;

    txTransfer_->device_handle = device_;
    txTransfer_->bEndpointAddress = EP_OUT;
    txTransfer_->callback = txTransferCallback;
    txTransfer_->context = this;

    Serial.println("[TONEX] TONEX ONE detectado y abierto");
    return submitRx();
}

void TonexUsbMvp::onDeviceGone(usb_device_handle_t handle) {
    if (handle == device_) closeTonex();
}

void TonexUsbMvp::closeTonex() {
    connected_ = false;
    ready_ = false;
    helloSent_ = false;
    pendingPreset_ = -1;

    if (rxTransfer_) { usb_host_transfer_free(rxTransfer_); rxTransfer_ = nullptr; }
    if (txTransfer_) { usb_host_transfer_free(txTransfer_); txTransfer_ = nullptr; }
    if (device_) {
        usb_host_interface_release(client_, device_, INTERFACE_NUMBER);
        usb_host_device_close(client_, device_);
        device_ = nullptr;
    }
    Serial.println("[TONEX] Desconectado");
}

bool TonexUsbMvp::submitRx() {
    if (!rxTransfer_ || !connected_) return false;
    rxTransfer_->num_bytes = RX_TRANSFER_SIZE;
    esp_err_t err = usb_host_transfer_submit(rxTransfer_);
    if (err != ESP_OK) Serial.printf("[USB] RX submit fallo: %s\n", esp_err_to_name(err));
    return err == ESP_OK;
}

void TonexUsbMvp::rxTransferCallback(usb_transfer_t* transfer) {
    auto* self = static_cast<TonexUsbMvp*>(transfer->context);
    if (transfer->status == USB_TRANSFER_STATUS_COMPLETED && transfer->actual_num_bytes > 0) {
        self->consumeRx(transfer->data_buffer, transfer->actual_num_bytes);
    }
    if (self->connected_) self->submitRx();
}

void TonexUsbMvp::txTransferCallback(usb_transfer_t* transfer) {
    auto* self = static_cast<TonexUsbMvp*>(transfer->context);
    xSemaphoreGive(self->txDone_);
}

bool TonexUsbMvp::sendRaw(const uint8_t* data, size_t length) {
    if (!connected_ || !txTransfer_ || length > TX_TRANSFER_SIZE) return false;
    while (xSemaphoreTake(txDone_, 0) == pdTRUE) {}
    memcpy(txTransfer_->data_buffer, data, length);
    txTransfer_->num_bytes = length;
    esp_err_t err = usb_host_transfer_submit(txTransfer_);
    if (err != ESP_OK) return false;
    return xSemaphoreTake(txDone_, pdMS_TO_TICKS(1000)) == pdTRUE && txTransfer_->status == USB_TRANSFER_STATUS_COMPLETED;
}

bool TonexUsbMvp::sendFramed(const uint8_t* payload, size_t length) {
    uint8_t framed[TX_TRANSFER_SIZE];
    size_t framedLength = addFraming(payload, length, framed, sizeof(framed));
    if (!framedLength) return false;
    return sendRaw(framed, framedLength);
}

bool TonexUsbMvp::sendHello() {
    Serial.println("[TONEX] Enviando HELLO...");
    return sendFramed(HELLO, sizeof(HELLO));
}

bool TonexUsbMvp::requestState() {
    Serial.println("[TONEX] Solicitando estado...");
    return sendFramed(GET_STATE, sizeof(GET_STATE));
}

void TonexUsbMvp::consumeRx(const uint8_t* data, size_t length) {
    if (length > sizeof(rxAssembly_) - rxAssemblyLength_) rxAssemblyLength_ = 0;
    memcpy(rxAssembly_ + rxAssemblyLength_, data, length);
    rxAssemblyLength_ += length;

    size_t start = 0;
    while (start < rxAssemblyLength_ && rxAssembly_[start] != 0x7E) ++start;
    if (start > 0) {
        memmove(rxAssembly_, rxAssembly_ + start, rxAssemblyLength_ - start);
        rxAssemblyLength_ -= start;
    }

    while (rxAssemblyLength_ >= 2) {
        size_t end = 1;
        while (end < rxAssemblyLength_ && rxAssembly_[end] != 0x7E) ++end;
        if (end >= rxAssemblyLength_) break;
        processFrame(rxAssembly_, end + 1);
        memmove(rxAssembly_, rxAssembly_ + end + 1, rxAssemblyLength_ - end - 1);
        rxAssemblyLength_ -= end + 1;
        while (rxAssemblyLength_ && rxAssembly_[0] != 0x7E) {
            memmove(rxAssembly_, rxAssembly_ + 1, --rxAssemblyLength_);
        }
    }
}

void TonexUsbMvp::processFrame(const uint8_t* frame, size_t length) {
    uint8_t decoded[1024];
    size_t decodedLength = 0;
    if (!removeFraming(frame, length, decoded, sizeof(decoded), decodedLength) || decodedLength < 3) return;
    if (decoded[0] != 0xB9 || decoded[1] != 0x03) return;

    size_t index = 2;
    uint16_t type = parseValue(decoded, decodedLength, index);
    uint16_t size = parseValue(decoded, decodedLength, index);
    parseValue(decoded, decodedLength, index);
    if (index > decodedLength || decodedLength - index != size) return;

    if (type == 0x0002) {
        Serial.println("[TONEX] HELLO recibido");
        requestState();
        return;
    }

    if (type == 0x0306 && size <= STATE_MAX) {
        memcpy(state_, decoded + index, size);
        stateLength_ = size;
        if (stateLength_ > OFFSET_SLOT_A_FROM_END) {
            currentSlot_ = state_[stateLength_ - OFFSET_CURRENT_SLOT_FROM_END];
            uint8_t a = state_[stateLength_ - OFFSET_SLOT_A_FROM_END];
            uint8_t b = state_[stateLength_ - OFFSET_SLOT_B_FROM_END];
            uint8_t c = state_[stateLength_ - OFFSET_SLOT_C_FROM_END];
            ready_ = true;
            Serial.printf("[TONEX] LISTO. A=%u B=%u C=%u Slot=%u\n", a + 1, b + 1, c + 1, currentSlot_);
        }
    }
}

bool TonexUsbMvp::setPreset(uint8_t preset) {
    if (!ready_ || stateLength_ <= OFFSET_SLOT_A_FROM_END) return false;
    uint8_t slot = currentSlot_;
    if (slot > 2) slot = 0;

    state_[OFFSET_STOMP_MODE] = (slot == 2) ? 1 : 0;
    state_[stateLength_ - OFFSET_DIRECT_MONITOR_FROM_END] = 1;
    state_[stateLength_ - OFFSET_BYPASS_FROM_END] = 0;
    state_[stateLength_ - OFFSET_CURRENT_SLOT_FROM_END] = slot;
    if (slot == 0) state_[stateLength_ - OFFSET_SLOT_A_FROM_END] = preset;
    else if (slot == 1) state_[stateLength_ - OFFSET_SLOT_B_FROM_END] = preset;
    else state_[stateLength_ - OFFSET_SLOT_C_FROM_END] = preset;

    uint8_t message[11 + STATE_MAX];
    const uint8_t prefix[] = {0xb9,0x03,0x81,0x06,0x03,0x82,0,0,0x80,0x0b,0x03};
    memcpy(message, prefix, sizeof(prefix));
    message[6] = stateLength_ & 0xFF;
    message[7] = (stateLength_ >> 8) & 0xFF;
    memcpy(message + sizeof(prefix), state_, stateLength_);

    Serial.printf("[TONEX] Cambiando a preset %u...\n", preset + 1);
    bool ok = sendFramed(message, sizeof(prefix) + stateLength_);
    Serial.println(ok ? "[TONEX] Comando enviado" : "[TONEX] Error al enviar");
    return ok;
}

uint16_t TonexUsbMvp::crc16(const uint8_t* data, size_t length) {
    uint16_t crc = 0xFFFF;
    for (size_t n = 0; n < length; ++n) {
        crc ^= data[n];
        for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc & 1) ? ((crc >> 1) ^ 0x8408) : (crc >> 1);
    }
    return static_cast<uint16_t>(~crc);
}

size_t TonexUsbMvp::addFraming(const uint8_t* input, size_t length, uint8_t* output, size_t capacity) {
    size_t out = 0;
    auto put = [&](uint8_t value) -> bool {
        if (value == 0x7E || value == 0x7D) {
            if (out + 2 > capacity) return false;
            output[out++] = 0x7D;
            output[out++] = value ^ 0x20;
        } else {
            if (out + 1 > capacity) return false;
            output[out++] = value;
        }
        return true;
    };
    if (capacity < 2) return 0;
    output[out++] = 0x7E;
    for (size_t i = 0; i < length; ++i) if (!put(input[i])) return 0;
    uint16_t crc = crc16(input, length);
    if (!put(crc & 0xFF) || !put((crc >> 8) & 0xFF) || out >= capacity) return 0;
    output[out++] = 0x7E;
    return out;
}

bool TonexUsbMvp::removeFraming(const uint8_t* input, size_t length, uint8_t* output, size_t capacity, size_t& outLength) {
    outLength = 0;
    if (length < 4 || input[0] != 0x7E || input[length - 1] != 0x7E) return false;
    for (size_t i = 1; i + 1 < length; ++i) {
        uint8_t value = input[i];
        if (value == 0x7D) {
            if (++i + 1 > length) return false;
            value = input[i] ^ 0x20;
        }
        if (outLength >= capacity) return false;
        output[outLength++] = value;
    }
    if (outLength < 2) return false;
    uint16_t received = static_cast<uint16_t>(output[outLength - 2]) | (static_cast<uint16_t>(output[outLength - 1]) << 8);
    outLength -= 2;
    return received == crc16(output, outLength);
}

uint16_t TonexUsbMvp::parseValue(const uint8_t* data, size_t length, size_t& index) {
    if (index >= length) return 0;
    if ((data[index] == 0x81 || data[index] == 0x82) && index + 2 < length) {
        uint16_t value = static_cast<uint16_t>(data[index + 1]) | (static_cast<uint16_t>(data[index + 2]) << 8);
        index += 3;
        return value;
    }
    if (data[index] == 0x80 && index + 1 < length) {
        uint16_t value = data[index + 1];
        index += 2;
        return value;
    }
    return data[index++];
}
