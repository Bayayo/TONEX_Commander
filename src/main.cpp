#include <Arduino.h>
#include "TonexUsbMvp.h"
#include "BleMidiFootController.h"

TonexUsbMvp tonex;
BleMidiFootController footController;

void onProgramChange(uint8_t program, void*) {
    tonex.requestPreset(program % 20);
}

void setup() {
    Serial.begin(115200);
    delay(1500);

    Serial.println();
    Serial.println("========================================");
    Serial.println("TONEX Commander MVP");
    Serial.println("BLE MIDI -> ESP32-S3 -> TONEX ONE");
    Serial.println("========================================");

    if (!tonex.begin()) {
        Serial.println("[FATAL] No se pudo iniciar USB Host");
        while (true) delay(1000);
    }

    footController.begin(onProgramChange, nullptr);
    Serial.println("[INFO] También puedes escribir 1..20 en el monitor serial");
}

void loop() {
    tonex.loop();
    footController.loop();

    if (Serial.available()) {
        int value = Serial.parseInt();
        while (Serial.available()) Serial.read();
        if (value >= 1 && value <= 20) tonex.requestPreset(static_cast<uint8_t>(value - 1));
    }

    delay(2);
}
