/* Bare-metal C library hooks. This application does not use file/terminal IO. */
#include <errno.h>
#include <sys/types.h>
int _close(int fd) { (void)fd; errno=ENOSYS; return -1; }
int _read(int fd, char *buffer, int size) {
    (void)fd; (void)buffer; (void)size; errno=ENOSYS; return -1;
}
int _write(int fd, const char *buffer, int size) {
    (void)fd; (void)buffer; (void)size; errno=ENOSYS; return -1;
}
off_t _lseek(int fd, off_t offset, int origin) {
    (void)fd; (void)offset; (void)origin; errno=ENOSYS; return (off_t)-1;
}
