#include <sys/stat.h>
#include <errno.h>

#undef errno
extern int errno;

#ifdef __cplusplus
extern "C" {
#endif

/// ***************************************************************************
/// @brief  Provide newlib syscall stubs without filesystem, terminal, or process I/O
/// @note   Read returns EOF; write discards data and reports all bytes written
///         Seek returns zero; stat and isatty report a character terminal
///         Close fails; getpid returns 1; kill fails with EINVAL
/// ***************************************************************************
int _close(int file) { return -1; }
int _lseek(int file, int ptr, int dir) { return 0; }
int _read(int file, char *ptr, int len) { return 0; }
int _write(int file, char *ptr, int len) { return len; }
int _fstat(int file, struct stat *st) { st->st_mode = S_IFCHR; return 0; }
int _isatty(int file) { return 1; }
int _getpid(void) { return 1; }
int _kill(int pid, int sig) { errno = EINVAL; return -1; }

#ifdef __cplusplus
}
#endif