#include "core.h"
#include "ff.h"
#include "diskio.h"
#include "spi2.h"

#if !FF_FS_READONLY || FF_MIN_SS != 512 || FF_MAX_SS != 512 || FF_LBA64
#error "SD disk I/O requires read-only FatFs with 512-byte sectors and 32-bit LBA"
#endif

enum {
    CMD0 = 0, 
    CMD1 = 1, 
    CMD8 = 8, 
    CMD12 = 12, 
    CMD16 = 16,
    CMD17 = 17, 
    CMD18 = 18, 
    CMD55 = 55, 
    CMD58 = 58, 
    ACMD41 = 0x80 | 41,
};

static const uint32_t BLOCK_SIZE = 512;

static bool g_card_ready = false;
static bool g_block_addressing = false;



/// ***************************************************************************
/// @brief  Receive bytes over SPI2 while sending 0xFF
/// @param  data: writable buffer for all received bytes
/// @param  size: number of bytes to receive
/// @return True if the SPI transfer succeeds
/// ***************************************************************************
static bool read_bytes(uint8_t* data, uint16_t size) {
    std::memset(data, 0xFF, size); // Keep MOSI high while reading
    return spi2_exchange(data, size);
}

/// ***************************************************************************
/// @brief  Poll the selected card until it returns the idle byte
/// @param  timeout_ms: maximum polling interval in milliseconds
/// @return True if the card returns 0xFF, false on timeout or SPI failure
/// ***************************************************************************
static bool wait_ready(uint32_t timeout_ms) {
    uint32_t start = HAL_GetTick();

    while (HAL_GetTick() - start < timeout_ms) {
        uint8_t value = 0;
        if (!read_bytes(&value, 1)) {
            return false;
        }
        if (value == 0xFF) {
            return true;
        }
    };

    return false;
}

/// ***************************************************************************
/// @brief  Deselect the card and send eight more clock pulses
/// @return True if the final SPI transfer succeeds
/// ***************************************************************************
static bool release_card(void) {
    uint8_t dummy = 0;
    spi2_deselect();
    return read_bytes(&dummy, 1);
}

/// ***************************************************************************
/// @brief  Send an SD command and read its first response byte
/// @param  cmd: command number, with bit 7 set for an application command
/// @param  arg: 32-bit command argument, sent most significant byte first
/// @return R1 response, or 0xFF if the transfer fails or no response arrives
/// @note   CMD12 continues the active transaction without changing chip select
/// ***************************************************************************
static uint8_t send_cmd(uint8_t cmd, uint32_t arg) {
    if (cmd & 0x80) {
        if (uint8_t r1 = send_cmd(CMD55, 0); r1 > 1) {
            return r1;
        }
        cmd &= 0x7F;
    }

    if (cmd != CMD12) {
        if (!release_card()) {
            return 0xFF;
        }

        spi2_select();
        uint8_t dummy = 0;
        if (!read_bytes(&dummy, 1) || !wait_ready(500)) {
            return 0xFF;
        }
    }

    uint8_t packet[] = {
        (uint8_t)(0x40 | cmd), 
        (uint8_t)(arg >> 24), 
        (uint8_t)(arg >> 16),
        (uint8_t)(arg >>  8), 
        (uint8_t)(arg >>  0), 
        (cmd == CMD0) ? (uint8_t)0x95 : cmd == CMD8 ? (uint8_t)0x87 : (uint8_t)0x01
    };
    if (!spi2_exchange(packet, sizeof(packet))) {
        return 0xFF;
    }

    uint8_t r1 = 0;
    if (cmd == CMD12 && !read_bytes(&r1, 1)) {
        return 0xFF; // Discard stuff byte.
    }
    for (unsigned i = 0; i < 10; ++i) {
        if (!read_bytes(&r1, 1)) {
            return 0xFF;
        }
        if (!(r1 & 0x80)) {
            return r1;
        }
    }
    return 0xFF;
}

/// ***************************************************************************
/// @brief  Wait for a data token and read one sector from the selected card
/// @param  buffer: writable buffer of at least 512 bytes
/// @return True if the token, data and trailing CRC bytes were received
/// @note   The CRC bytes are read but not checked
/// ***************************************************************************
static bool receive_block(uint8_t* buffer) {
    uint32_t start = HAL_GetTick();

    while (HAL_GetTick() - start < 200) {
        uint8_t token = 0;
        if (!read_bytes(&token, 1)) {
            return false;
        }
        if (token == 0xFE) {
            uint8_t crc[2] = {};
            return read_bytes(buffer, BLOCK_SIZE) && read_bytes(crc, sizeof(crc));
        }
        if (token != 0xFF) {
            return false;
        }
    }

    return false;
}

/// ***************************************************************************
/// @brief  Repeat the initialization command while the card reports idle
/// @param  cmd: initialization command number, encoded as for send_cmd()
/// @param  arg: 32-bit command argument
/// @return True if the card exits idle, false on error or timeout
/// ***************************************************************************
static bool wait_init(uint8_t cmd, uint32_t arg) {
    uint32_t start = HAL_GetTick();

    while (HAL_GetTick() - start < 1000) {
        uint8_t r1 = send_cmd(cmd, arg);
        if (r1 == 0) {
            return true;
        }
        if (r1 != 1) {
            return false;
        }
    }

    return false;
}

/// ***************************************************************************
/// @brief  Start the card in SPI mode and determine the sector addressing mode
/// @return True if the card accepts 512-byte sector reads
/// @note   The caller must deselect the card after this function returns
/// ***************************************************************************
static bool init_card(void) {
    uint8_t response[4] = {};
    uint8_t clocks[10] = {};
    if (!read_bytes(clocks, sizeof(clocks)) || send_cmd(CMD0, 0) != 1) {
        return false;
    }

    uint8_t r1 = send_cmd(CMD8, 0x1AA);
    if (r1 == 1) {
        if (!read_bytes(response, sizeof(response)) || response[2] != 1 || response[3] != 0xAA) {
            return false;
        }
        if (!wait_init(ACMD41, 1UL << 30) || send_cmd(CMD58, 0) != 0) {
            return false;
        }
        if (!read_bytes(response, sizeof(response))) {
            return false;
        }
        g_block_addressing = (response[0] & 0x40) != 0;
    } else if (r1 == 0x05) {
        uint8_t cmd = send_cmd(ACMD41, 0) <= 1 ? ACMD41 : CMD1; // SDv1 or MMCv3
        if (!wait_init(cmd, 0)) {
            return false;
        }
    } else {
        return false;
    }
    return g_block_addressing || send_cmd(CMD16, BLOCK_SIZE) == 0;
}

/// ***************************************************************************
/// @brief  Initialize SPI2 and the SD card, then select the fast SPI speed on success
/// @return True if initialization succeeds and the driver marks the card ready
/// ***************************************************************************
static bool sdcard_init(void) {
    g_card_ready = false;
    g_block_addressing = false;

    spi2_init();
    HAL_Delay(10);
    bool ok = init_card();

    g_card_ready = release_card() && ok;
    if (g_card_ready) {
        spi2_set_fast_speed();
    }

    return g_card_ready;
}

/// ***************************************************************************
/// @brief  Read consecutive sectors and release the card when the transfer ends
/// @param  buffer: writable buffer of at least count times 512 bytes
/// @param  lba: first logical sector number
/// @param  count: number of sectors, at least one
/// @return True if the entire transfer succeeds
/// ***************************************************************************
static bool sdcard_read_blocks(uint8_t* buffer, uint32_t lba, uint32_t count) {
    if (!g_card_ready || count > SIZE_MAX / BLOCK_SIZE) {
        return false;
    }

    uint32_t last_lba = g_block_addressing ? UINT32_MAX : UINT32_MAX / BLOCK_SIZE;
    if (lba > last_lba || count - 1 > last_lba - lba) {
        return false;
    }

    uint32_t address = g_block_addressing ? lba : lba * BLOCK_SIZE;
    bool multiple = count > 1;

    bool ok = send_cmd(multiple ? CMD18 : CMD17, address) == 0;
    if (ok) {
        for (uint32_t i = 0; i < count && ok; ++i) {
            ok = receive_block(buffer + i * BLOCK_SIZE);
        }
        if (multiple) {
            bool stopped = send_cmd(CMD12, 0) == 0 && wait_ready(500);
            ok = ok && stopped;
        }
    }
    
    ok = release_card() && ok;
    if (!ok) {
        g_card_ready = false;
    }
    return ok;
}


//
// FatFs disk I/O interface
/// ***************************************************************************
/// @brief  Get the cached SD card status
/// @param  pdrv: physical drive number, ignored because there is one drive
/// @return STA_OK if the driver marks the card ready, STA_NOINIT otherwise
/// ***************************************************************************
DSTATUS disk_status(BYTE) {
    return g_card_ready ? STA_OK : STA_NOINIT;
}

/// ***************************************************************************
/// @brief  Initialize the SD card in SPI mode
/// @param  pdrv: physical drive number, ignored because there is one drive
/// @return STA_OK on success or STA_NOINIT on failure
/// ***************************************************************************
DSTATUS disk_initialize(BYTE) {
    return sdcard_init() ? STA_OK : STA_NOINIT;
}

/// ***************************************************************************
/// @brief  Read consecutive 512-byte sectors from the SD card
/// @param  pdrv: physical drive number, ignored because there is one drive
/// @param  buff: writable buffer for all requested sectors
/// @param  sector: first logical sector number
/// @param  count: number of sectors to read, at least one
/// @return RES_OK on success, RES_NOTRDY if not ready, or RES_ERROR on read failure
/// ***************************************************************************
DRESULT disk_read(BYTE, BYTE* buff, LBA_t sector, UINT count) {
    if (!g_card_ready) {
        return RES_NOTRDY;
    }
    return sdcard_read_blocks(buff, sector, count) ? RES_OK : RES_ERROR;
}

/// ***************************************************************************
/// @brief  Handle CTRL_SYNC for the read-only SD card without writing data
/// @param  pdrv: physical drive number, ignored because there is one drive
/// @param  cmd: FatFs control command; only CTRL_SYNC is supported
/// @param  buff: command buffer, ignored and can be null
/// @return RES_OK if ready, RES_NOTRDY if not ready, or RES_PARERR for other commands
/// ***************************************************************************
DRESULT disk_ioctl(BYTE, BYTE cmd, void*) {
    if (cmd != CTRL_SYNC) {
        return RES_PARERR;
    }
    return g_card_ready ? RES_OK : RES_NOTRDY; // Read-only: there are no pending writes to flush.
}
