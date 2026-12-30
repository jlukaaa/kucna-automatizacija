#ifndef COMMON_NFC_TAG_H
#define COMMON_NFC_TAG_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define NFC_TAG_ADDR7 0x56u
typedef enum {
    NFC_TAG_OK, NFC_TAG_ARGUMENT, NFC_TAG_IO, NFC_TAG_CRC,
    NFC_TAG_PROTOCOL, NFC_TAG_STATUS, NFC_TAG_RELEASE, NFC_TAG_CAPACITY
} nfc_tag_result_t;

typedef struct {
    void *ctx;
    /* All transport calls return true on success; use bounded timeouts.
       Address is 7-bit. rx must wait until the reply is ready. */
    bool (*tx)(void *, uint8_t addr, const uint8_t *, size_t);
    bool (*rx)(void *, uint8_t addr, uint8_t *, size_t);
    /* Release I2C session using datasheet section 7.4, not RF Deselect. */
    bool (*release)(void *);
} nfc_tag_io_t;

/* CRC-A, init 0x6363; frame CRC is little-endian. */
uint16_t nfc_tag_crc(const uint8_t *data, size_t n);
/* Read-only probe: acquire session, select NDEF app, release session. */
nfc_tag_result_t nfc_tag_probe(const nfc_tag_io_t *io);
/* Read raw NDEF bytes, not NLEN. Standard 2-byte NLEN, one NDEF file.
   No EEPROM writes or security changes. len is valid only on success. */
nfc_tag_result_t nfc_tag_read(const nfc_tag_io_t *io, uint8_t *out,
                              size_t capacity, size_t *len);
#endif
