# MG-30 Linux uploader

Experimental. Tested on one English MG-30. After all 87,083 blocks transferred
over USB interrupt OUT, the pedal booted and its owner confirmed version
`6.0.5` on the display. This matches the version at offset `0x214` in the
Gen2 V1.0.5 package. Only for the English MG-30 and the
supplied EN Gen2 V1.0.5 binary. The USB name cannot confirm language.
[NUX warns](https://nuxaudio.com/product/mg30/) this can damage Mandarin units.
[NUX update instructions](https://www.nux.us/blogs/news/mg-30-firmware-updates)
warn that settings reset. Back up presets first. Gen2 requires Gen2 QuickTone.
Keep a supported recovery setup available. A failed upload may leave the pedal unusable.

## Build and test offline

Requires gcc, pkg-config, libusb-1.0 and OpenSSL development files, unzip,
and Python 3 for tests. Run from this directory.

```sh
gcc -Wall -Wextra -O2 mg30.c -o mg30 $(pkg-config --cflags --libs libusb-1.0 libcrypto)
python3 test.py
unzip -p *Firmware*Windows.zip '*.bin' | ./mg30 check
```

## Connect

With the pedal off, connect power and USB data. Hold Down and Up while powering
on until Device Firmware Update appears. Close other USB editors.

```sh
lsusb -d 9527:c157
./mg30 probe
```

If access is denied, verify the single MG-30 DFU entry and use its current
bus and device numbers below. These can change on reconnect. This ACL
grants your account access until the device disconnects.

```sh
sudo setfacl -m "u:$(id -un):rw" /dev/bus/usb/006/011
./mg30 probe
```

## Write only after confirming English hardware and backups

Keep stable power and USB connected, disable sleep and let the transfer finish.
This command starts writing immediately after validation.

```sh
unzip -p *Firmware*Windows.zip '*.bin' | ./mg30 flash-english-mg30
```

Transfer completion only confirms USB delivery. Follow the NUX instructions
for restart after completion. Allow first boot to finish uninterrupted.
Check the version on the pedal. NUX recommends a factory reset and expression
pedal recalibration. On error record the block and message, keep power connected
and seek NUX recovery guidance.

## Implementation notes

Derived from the supplied Mac updater 2.2.1, x86-64 DfuFileReader and
HID_Write_Thread::run. Both ZIPs contain identical firmware. The digest pins
those bytes, without independently authenticating their origin. The BINA
directory entry at 0x230 specifies 87,083 blocks from offset 3231, excluding
the 256-byte EXTR trailer. Each block becomes nine HID interrupt outputs on endpoint 0x02
(01, part 0–8, two zeros, 60 bytes). The connected unit exposed interface
0 with unnumbered 64-byte reports. The port stops on transfer errors instead
of retrying potentially delivered packets. No flash readback is implemented.
The reports subcommand emits binary reports to stdout for offline testing.

### Offline USB simulation

The following test substitutes a fake USB transfer function, checks setup
fields and injects 25 failures. It never opens a USB device. The 25 stop
messages are expected. Run in Bash with assertions enabled.

```bash
set -eo pipefail
gcc -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all test_usb.c -Wl,--wrap=libusb_interrupt_transfer -o test_usb $(pkg-config --cflags --libs libusb-1.0 libcrypto)
unzip -p *Firmware*Windows.zip '*.bin' | ./test_usb > simulated.reports
unzip -p *Firmware*MacOS.zip '*.bin' | ./mg30 reports | cmp - simulated.reports
```

This checks host behavior only. An error after writing begins could leave
the pedal partially programmed even when the uploader stops correctly.

## QuickTone on Linux

The Windows 2.6.7.16 ZIP contains the standalone editor. Its window opened
under Wine 11.23 on CachyOS. The launcher requires Bash, Wine and unzip.
Keep the supplied Windows ZIP alongside the launcher.

1. Power up the MG-30 normally and connect it with a USB data cable.
2. Check for the pedal with `aconnect -l` (alsa-utils).
3. Run `./quicktone` from this directory. If you connected the pedal after
   opening QuickTone, close the editor and relaunch it to refresh MIDI ports.

QuickTone uses Windows MIDI through Wine. The DFU USB permission used by
the flasher doesn't apply here. The launcher keeps the executable and Wine
prefix in `.quicktone/`. Preserve this directory if it contains editor data.
A separate prefix keeps Wine settings separate, but doesn't sandbox file access.

If the MG-30 appears in `amidi -l` but not `aconnect -l`, the launcher
can start a temporary ALSA bridge (requires a C compiler and alsa-lib
headers). This worked on CachyOS with Wine 11.23. QuickTone exchanged MIDI
data in both directions. Close QuickTone before disconnecting the pedal.
