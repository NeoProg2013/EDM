#include "sdcard.h"

bool sdcard_init(void) {
    // TODO: Initialize the SD card over SPI.
    return false;
}

bool sdcard_is_ready(void) {
    return false;
}

bool sdcard_read_blocks(uint8_t* buffer, uint32_t lba, uint32_t count) {
    (void)buffer;
    (void)lba;
    (void)count;
    return false;
}
