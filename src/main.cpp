#include <Arduino.h>
#include "BleMidiClient.h"


BleMidiClient bleClient;

void setup()
{
    Serial.begin(115200);

    // Esperar a que aparezca el puerto serie (USB CDC)
    while (!Serial)
    {
        delay(10);
    }

    delay(1000);

    Serial.println();
    Serial.println("========================================");
    Serial.println("      TONEX COMMANDER");
    Serial.println("========================================");
    Serial.println();

    bleClient.begin();
}

void loop()
{
    bleClient.loop();

    // Evita ocupar el CPU al 100%
    delay(5);
}