#include "BleMidiServer.h"
#include "BleMidiClient.h"

BleMidiServer bleServer;
BleMidiClient bleClient;

void setup()
{
    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("=================================");
    Serial.println("      TONEX Commander V1");
    Serial.println("=================================");

    if(bleServer.begin())
    {
        Serial.println("[SERVER] OK");
    }
    else
    {
        Serial.println("[SERVER] ERROR");
    }

    if(bleClient.begin())
    {
        Serial.println("[CLIENT] OK");
    }
    else
    {
        Serial.println("[CLIENT] ERROR");
    }

    bleClient.scan();
}

void loop()
{
    delay(1000);
}