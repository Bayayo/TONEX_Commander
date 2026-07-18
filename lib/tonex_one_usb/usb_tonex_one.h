#ifndef USB_TONEX_ONE_H
#define USB_TONEX_ONE_H

#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "usb_comms.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_PRESETS_TONEX_ONE 20

void usb_tonex_one_handle(class_driver_t* driver_obj);

void usb_tonex_one_init(
    class_driver_t* driver_obj,
    QueueHandle_t comms_queue
);

void usb_tonex_one_deinit(void);

void usb_tonex_one_preallocate_memory(void);

esp_err_t usb_tonex_one_load_preset_to_slot_a(uint16_t preset);

esp_err_t usb_tonex_one_load_preset_to_slot_b(uint16_t preset);

#ifdef __cplusplus
}
#endif

#endif