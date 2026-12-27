// Offline only. Link with --wrap=libusb_interrupt_transfer. No USB handle is opened.
#include <assert.h>
#define main uploader_main
#include "mg30.c"
#undef main

static int calls, fail_at, failure;
static unsigned char dummy;
static libusb_device_handle *fake = (void *)&dummy;

int __wrap_libusb_interrupt_transfer(libusb_device_handle *dev, unsigned char endpoint,
    unsigned char *data, int length, int *actual, unsigned int timeout) {
    assert(dev == fake && endpoint == 2);
    assert(length == 64 && timeout == 10000);
    int i = calls++;
    *actual = 0;
    if (i == fail_at) {
        if (failure < 0) return failure;
        *actual = failure;
        return 0;
    }
    *actual = length;
    if (fail_at < 0) assert(fwrite(data, 1, length, stdout) == (size_t)length);
    return 0;
}

int main(void) {
    assert(validate());
    fail_at = -1;
    assert(transfer(fake) == 0 && calls == 783747);
    int positions[] = {0, 8, 9, 391873, 783746};
    int errors[] = {0, 63, LIBUSB_ERROR_TIMEOUT, LIBUSB_ERROR_NO_DEVICE, LIBUSB_ERROR_PIPE};
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            calls = 0;
            fail_at = positions[i];
            failure = errors[j];
            assert(transfer(fake) == 1 && calls == fail_at + 1);
        }
    }
    return fflush(stdout) != 0;
}
