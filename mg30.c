// Linux port of the HID upload path in NUX Device Updater 2.2.1.
#include <libusb.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SIZE = 47028307, OFFSET = 3231, BLOCKS = 87083, BLOCK = 540 };
_Static_assert(OFFSET + BLOCKS * BLOCK == SIZE - 256, "BINA boundary");
static unsigned char image[SIZE];
static const char digest[] =
    "f66bf97e02c575d726f08a9b65e02de1266517696cc2d01cb1413e72f4ff9a62";

static int validate(void) {
    unsigned char hash[32];
    char hex[65];
    if (fread(image, 1, SIZE, stdin) != SIZE || getchar() != EOF ||
        ferror(stdin) || !SHA256(image, SIZE, hash)) return 0;
    for (int i = 0; i < 32; i++)
        sprintf(hex + 2*i, "%02x", hash[i]);
    return !strcmp(hex, digest);
}

static int transfer(libusb_device_handle *dev) {
    // Unnumbered HID output report. The HIDAPI dummy ID isn't on the wire.
    unsigned char report[64] = {1};
    for (int b = 0; b < BLOCKS; b++) {
        for (int part = 0; part < 9; part++) {
            report[1] = part;
            const unsigned char *src = image + OFFSET + b*BLOCK + part*60;
            memcpy(report + 4, src, 60);
            if (!dev) {
                if (fwrite(report, 1, 64, stdout) != 64) return 1;
                continue;
            }
            int n = 0;
            int status = libusb_interrupt_transfer(dev, 0x02, report, sizeof report,
                                                   &n, 10000);
            if (status < 0) n = status;
            if (n != 64) {
                fprintf(stderr, "\nStopped at block %d, part %d (%s). Keep power connected.\n",
                        b+1, part, n < 0 ? libusb_error_name(n) : "short write");
                return 1; // A timed-out transfer may already have reached the device.
            }
        }
        if (dev && b % 500 == 0)
            fprintf(stderr, "\rSent %d/%d blocks", b+1, BLOCKS);
    }
    if (!dev) return fflush(stdout) != 0;
    fprintf(stderr, "\rSent all %d blocks. Wait for pedal completion and verify version.\n", BLOCKS);
    return 0;
}

static int inspect(libusb_device_handle *dev, struct libusb_device_descriptor *desc) {
    unsigned char name[256];
    int len = libusb_get_string_descriptor_ascii(dev, desc->iProduct, name, sizeof name);
    if (len < 0) return len;
    fprintf(stderr, "9527:c157 product '%s'\n", name);
    if (len != 13 || memcmp(name, "NUX MG-30 DFU", 13))
        return LIBUSB_ERROR_NO_DEVICE;
    struct libusb_config_descriptor *cfg;
    int err = libusb_get_active_config_descriptor(libusb_get_device(dev), &cfg);
    if (err) return err;
    int iface = -1, count = 0;
    for (int i = 0; i < cfg->bNumInterfaces; i++) {
        const struct libusb_interface *it = &cfg->interface[i];
        if (it->num_altsetting == 1 && it->altsetting->bInterfaceClass == LIBUSB_CLASS_HID) {
            iface = it->altsetting->bInterfaceNumber;
            const struct libusb_interface_descriptor *alt = it->altsetting;
            for (int j = 0; j < alt->bNumEndpoints; j++) {
                const struct libusb_endpoint_descriptor *ep = &alt->endpoint[j];
                if (ep->bEndpointAddress == 2 && ep->bmAttributes == 3 &&
                    ep->wMaxPacketSize == 64 && iface == 0) count++;
            }
        }
    }
    libusb_free_config_descriptor(cfg);
    return count == 1 && iface == 0 ? iface : LIBUSB_ERROR_NOT_SUPPORTED;
}

static int run(int flash) {
    libusb_device **list;
    ssize_t n = libusb_get_device_list(NULL, &list);
    if (n < 0) return n;
    libusb_device_handle *dev = NULL;
    int err = LIBUSB_ERROR_NO_DEVICE;
    for (ssize_t i = 0; i < n; i++) {
        struct libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(list[i], &desc) ||
            desc.idVendor != 0x9527 || desc.idProduct != 0xc157) continue;
        if (dev) {
            fprintf(stderr, "Multiple DFU devices. Connect only the MG-30.\n");
            err = LIBUSB_ERROR_BUSY;
            break;
        }
        err = libusb_open(list[i], &dev);
        if (err) break;
        err = inspect(dev, &desc);
        if (err < 0) break;
        fprintf(stderr, "Matched MG-30 DFU HID interface %d. Language unknown.\n", err);
    }
    libusb_free_device_list(list, 1);
    if (err >= 0 && flash) {
        int iface = err;
        err = libusb_set_auto_detach_kernel_driver(dev, 1);
        if (!err) err = libusb_claim_interface(dev, iface);
        if (!err) {
            err = transfer(dev);
            libusb_release_interface(dev, iface);
        }
    } else if (err >= 0) err = 0;
    if (dev) libusb_close(dev);
    return err;
}

int main(int argc, char **argv) {
    if (argc != 2 || (strcmp(argv[1], "check") && strcmp(argv[1], "reports") &&
        strcmp(argv[1], "probe") && strcmp(argv[1], "flash-english-mg30"))) {
        fprintf(stderr, "Usage: mg30 check|reports|probe|flash-english-mg30 < firmware.bin\n");
        return 2;
    }
    int flash = !strcmp(argv[1], "flash-english-mg30");
    if (strcmp(argv[1], "probe")) {
        if (!validate()) {
            fprintf(stderr, "Expected exact MG-30 EN Gen2 V1.0.5 binary on stdin.\n");
            return 1;
        }
        fprintf(stderr, "Verified MG-30 EN Gen2 V1.0.5 file digest. English units only!\n");
        if (!flash) return !strcmp(argv[1], "reports") ? transfer(NULL) : 0;
    }
    int err = libusb_init(NULL);
    if (!err) {
        err = run(flash);
        libusb_exit(NULL);
    }
    if (err < 0) fprintf(stderr, "USB failure: %s\n", libusb_error_name(err));
    return err != 0;
}
