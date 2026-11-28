/* FatFs disk I/O adapter for the read-only SPI SD card. */
#include "ff.h"
#include "diskio.h"
#include "sdcard.h"

#if !FF_FS_READONLY || FF_MIN_SS != 512 || FF_MAX_SS != 512 || FF_LBA64
#error "SD disk I/O requires read-only FatFs with 512-byte sectors and 32-bit LBA"
#endif

DSTATUS disk_status(BYTE) {
    return sdcard_is_ready() ? STA_OK : STA_NOINIT;
}

DSTATUS disk_initialize(BYTE) {
    return sdcard_init() ? STA_OK : STA_NOINIT;
}

DRESULT disk_read(BYTE, BYTE* buff, LBA_t sector, UINT count) {
    if (!sdcard_is_ready()) {
        return RES_NOTRDY;
    }
    return sdcard_read_blocks(buff, sector, count) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE, BYTE cmd, void*) {
    if (cmd != CTRL_SYNC) {
        return RES_PARERR;
    }
    return sdcard_is_ready() ? RES_OK : RES_NOTRDY; // Read-only: there are no pending writes to flush.
}
