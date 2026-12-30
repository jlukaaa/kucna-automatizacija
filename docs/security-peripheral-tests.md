# Security peripheral drivers and tests

Add this overlay at the existing repository root. It adds files only;
it does not replace the existing firmware, Makefiles, CubeMX project,
or other common libraries. No Zigbee changes.

## Layout

- `common/lib/motion.c/.h`: warm-up/debounce and motion state.
- `common/lib/keypad.c/.h`: 4x4 active-low matrix scan, debounce,
  repeated-key suppression and multi-key rejection.
- `common/lib/nfc_tag.c/.h`: M24SR64-Y I2C command framing, CRC-A,
  NDEF application selection and bounded raw NDEF read.
- `tests/c/test_motion.c`, `test_keypad.c`, `test_nfc_tag.c`: host
  tests using asserts and mock GPIO/I2C.
- `tests/c/security.mk`: opt-in host test Makefile.
- `tests/hardware/security/`: STM32F4 HAL hardware test and pin map.

Drivers have no HAL, MQTT, USB, or logging dependency. The production
application can use them without the hardware test harness.

## 1. Run tests on Debian (repository root)

```sh
make -C tests/c -f security.mk
make -C tests/c -f security.mk clean
```

Expected: motion: PASS, keypad: PASS, nfc_tag: PASS.
This verifies software logic using simulations, not physical hardware.
The host tests each have their own main() and are never linked into firmware.
Later, add these test targets to the existing tests/c/Makefile following
its conventions, if desired. Its actual contents were not supplied.

## 2. Review pin map before flashing

The following are defaults from the prior standalone security test,
NOT verified against this repository's docs/pinout.md, firmware/komfor.ioc,
or Fusion socket schematic. Resolve conflicts with Ethernet, TFT, comfort,
energy, etc. first. In particular, PG0–7 must not be assigned to FSMC or
other functions at the same time.

| Function | Default pins | Mode |
|---|---|---|
| Motion enable | PE13 | push-pull output, initially low |
| Motion output | PD2 | GPIO input, no pull if actively driven |
| Keypad rows R1–R4 | PG4–PG7 | open-drain outputs, initially HIGH |
| Keypad columns C1–C4 | PG0–PG3 | inputs, pull-up |
| NFC I2C1 SCL / SDA | PB8 / PB9 | AF4 OD, external pull-ups to 3.3 V |
| NFC DIS (mikroBUS RST) | PE12 | push-pull output, initially LOW |
| NFC GPO (optional) | PD4 | input pull-up; not required by this driver |

Set the above in CubeMX only if they match your real connections.
Use 100 kHz I2C initially, 7-bit addressing. In the driver the address is
0x56; the adapter shifts it to 0xAC for HAL calls. The device is NFC Tag
Click MIKROE-1726, not the PN7120 reader.

Regenerate code, preserving USER CODE sections. Back up the firmware
Makefile and custom patches before generating. Update
tests/hardware/security/security_test_config.h if routing differs.
Check GPIO clocks and external pull-ups. The release sequence assumes the
I2C pins are configured AF open-drain with no internal pulls and external
pull-ups. It temporarily switches them to GPIO OD, then restores AF.

## 3. Firmware integration (opt-in hardware test build)

In firmware/Makefile, add the following **before** the object-list and
vpath rules, after the initial C_SOURCES/C_INCLUDES definitions. Do not
put these on an existing backslash continuation line.

```make
C_SOURCES += ../common/lib/motion.c \
             ../common/lib/keypad.c \
             ../common/lib/nfc_tag.c
C_INCLUDES += -I../common/lib

# Hardware test build only:
C_SOURCES += ../tests/hardware/security/security_hw_test.c
C_INCLUDES += -I../tests/hardware/security
```

If the existing Makefile already includes common/lib sources automatically,
do not add them twice. Update scripts/patch-makefile.sh if it maintains
the generated Makefile. Actual Makefile contents were not supplied.
For production builds omit the test-only lines above (and harness calls).
Do not compile tests/c/*.c with the STM32 project.

In firmware/Core/Src/main.c or a dedicated test application, add in an
appropriate USER CODE include section:

```c
#include "security_hw_test.h"
```

You need a logger with the signature `void logger(const char *line)`.
It must copy the line to an existing USB CDC TX queue (or another
working serial logger) before returning; the test passes stack buffers.
If your standalone Test_Log is available, a wrapper is:

```c
static void security_logger(const char *line)
{
    Test_Log("%s", line);
}
```

Declare the wrapper in a USER CODE section and include its actual header.
Use the existing suitable logger if Test_Log is absent in this repository.

After the generated GPIO/I2C initialization and logger initialization:

```c
SecurityTest_Init(&hi2c1, security_logger);
```

In the main loop (do not replace existing network/USB service calls):

```c
SecurityTest_Task(HAL_GetTick());
```

Route a received 'n' from your existing terminal command handler to:

```c
SecurityTest_NFC();
```

Do not call this on every loop. It is a synchronous diagnostic and can
block during bounded I2C transfers and token release. It must run in
main/task context, never an interrupt. The I2C bus must be exclusively
owned during the whole operation (no other I2C/DMA/interrupt transfers);
avoid the test while other I2C devices have timing-sensitive traffic.
For integration into networking/production firmware, serialize bus access
and schedule NFC outside time-critical loops, or design an asynchronous
transport. Keep existing USB CDC and Ethernet services/configuration intact.

```sh
cd firmware
make clean
make -j4
```

Flash the resulting ELF/HEX using the existing CODEGRIP workflow.
Connect to the working serial logger. This overlay does not add a CDC
stack to a project that does not already contain one.

## 4. Actual hardware test

- Motion: wait 60 s, move in front of the PIR, then wait for it to go
  inactive. Expect ON, OFF and one PASS after both have been observed.
- Keypad: press each of the 16 keys one at a time, releasing between
  presses. Expect their characters and PASS: 16/16 keys. If mapping
  is mirrored/transposed check row/column order in the config.
- NFC: write a small NDEF Text record such as STM32 NFC TEST OK
  with NFC Tools on your phone. Move the phone away, then send 'n'
  via the serial interface. Expect a successful raw NDEF hex dump.
  Read the same message again with the phone to confirm RF access.
  An empty NDEF file yields zero bytes, not proof that phone-to-MCU
  data transfer works. The diagnostic does not write the EEPROM.
  Supported: ordinary unlocked Type 4 NDEF file, 2-byte NLEN, first
  NDEF TLV, 256-byte test buffer. The driver can read larger messages
  if the caller provides a larger buffer; no WTX/chaining/password
  protocol is implemented. The HAL adapter has not been tested on target.
  Result codes: 0=OK, 1=argument, 2=transport, 3=CRC, 4=protocol,
  5=tag status, 6=session release/bus restore, 7=buffer too small.
  If release fails, check pin configuration, bus idle/ownership and
  pull-ups; power cycle the board before retesting RF. No forced KillRF
  or password commands are sent.

## 5. Commit

From the repository root (after reviewing the changes):

```sh
git status --short
git add common/lib/motion.c common/lib/motion.h \
        common/lib/keypad.c common/lib/keypad.h \
        common/lib/nfc_tag.c common/lib/nfc_tag.h \
        tests/c/test_motion.c tests/c/test_keypad.c \
        tests/c/test_nfc_tag.c tests/c/security.mk \
        tests/hardware/security docs/security-peripheral-tests.md
git diff --cached --stat
git commit -m "Add shared motion, keypad and NFC tag drivers and tests"
```

Separately review and commit any local firmware changes. A git push is
not performed by this overlay.

## NFC references

- https://www.mikroe.com/nfc-tag-click
- https://www.st.com/resource/en/datasheet/m24sr64-y.pdf
  (sections 5.5, 5.10, 7.4, 8.1–8.2 and Table 78).
- The I2C token release is implemented as the datasheet START timeout
  sequence, not the obsolete RF Deselect command.
