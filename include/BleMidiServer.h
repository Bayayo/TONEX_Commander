#ifndef BLE_MIDI_SERVER_H
#define BLE_MIDI_SERVER_H

class BleMidiServer
{
public:

    // Constructor
    BleMidiServer();

    // Inicializa el servidor BLE
    void begin();

private:

    // Estado del servidor
    bool connected;
};

#endif