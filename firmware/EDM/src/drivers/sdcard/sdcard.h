#ifndef SDCARD_H
#define SDCARD_H

#include <stdbool.h>
#include <stdint.h>

bool sdcard_init(void);
bool sdcard_is_ready(void);

// Read count consecutive 512-byte blocks starting at lba.
// Return true only after all requested blocks have been read.
bool sdcard_read_blocks(uint8_t* buffer, uint32_t lba, uint32_t count);

#endif
