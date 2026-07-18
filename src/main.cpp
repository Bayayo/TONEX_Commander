#include <Arduino.h>

#include "UsbHostManager.h"
#include "Version.h"

namespace
{
    UsbHostManager usbHostManager;

    constexpr uint32_t SERIAL_BAUD_RATE = 115200;
    constexpr uint32_t STARTUP_DELAY_MS = 1500;
    constexpr uint32_t STATUS_INTERVAL_MS = 5000;

    uint32_t lastStatusTime = 0;
    bool previousTonexState = false;

    void printBanner()
    {
        /*
        Serial.println();
        Serial.println("========================================");
        Serial.println("      TONEX COMMANDER");
        Serial.println("========================================");
        Serial.println();
        */
        Serial.println();
        Serial.println("========================================");
        Serial.println(AppVersion::FULL_NAME);
        Serial.println("Objetivo: detectar TONEX ONE por USB");
        Serial.println("VID esperado: 0x1963");
        Serial.println("PID esperado: 0x00D1");
        Serial.println("========================================");
        Serial.println();
    }

    void printCurrentStatus()
    {
        Serial.println();
        Serial.println("[APP] Estado actual");

        Serial.printf(
            "[APP] USB Host: %s\n",
            usbHostManager.isStarted()
                ? "iniciado"
                : "no iniciado"
        );

        Serial.printf(
            "[APP] TONEX ONE: %s\n",
            usbHostManager.isTonexConnected()
                ? "conectado"
                : "no conectado"
        );
    }
}

void setup()
{
    Serial.begin(SERIAL_BAUD_RATE);

    delay(STARTUP_DELAY_MS);

    printBanner();

    if (!usbHostManager.begin())
    {
        Serial.println();
        Serial.println("[APP] ERROR FATAL");
        Serial.println(
            "[APP] No fue posible inicializar USB Host."
        );

        Serial.println(
            "[APP] Reinicia el ESP32-S3 despues de revisar "
            "la configuracion."
        );

        return;
    }

    previousTonexState =
        usbHostManager.isTonexConnected();

    lastStatusTime = millis();
}

void loop()
{
    if (!usbHostManager.isStarted())
    {
        delay(1000);
        return;
    }

    const bool currentTonexState =
        usbHostManager.isTonexConnected();

    if (currentTonexState != previousTonexState)
    {
        previousTonexState = currentTonexState;

        Serial.println();

        if (currentTonexState)
        {
            Serial.println(
                "[APP] TONEX ONE disponible para la siguiente fase."
            );
        }
        else
        {
            Serial.println(
                "[APP] TONEX ONE ya no esta disponible."
            );
        }
    }

    const uint32_t currentTime = millis();

    if (
        currentTime - lastStatusTime >=
        STATUS_INTERVAL_MS
    )
    {
        lastStatusTime = currentTime;
        printCurrentStatus();
    }

    delay(20);
}

    

