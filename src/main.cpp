#include <Arduino.h>
#include "Version.h"

void setup()
{
    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("==============================");
    Serial.println(FW_NAME);
    Serial.print("Version: ");
    Serial.println(FW_VERSION);
    Serial.println("==============================");
}

void loop()
{
}