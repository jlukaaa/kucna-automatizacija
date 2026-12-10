#ifndef DALI_FRAME_H
#define DALI_FRAME_H

#include <stddef.h>
#include <stdint.h>

/*
 * DALI forward frame (upravljac -> svjetiljka), cista logika bez HAL-a pa se testira na racunaru.
 *
 * Okvir: 1 start bit, 8 bita adrese, 8 bita naredbe (MSB prvi), 2 stop bita (linija mirna/visoka).
 * Brzina 1200 bps, Manchester: svaki bit su dvije poluperiode Te = 416.67 us. Logicka 1 je rastuca ivica
 * usred bita (prvo nisko, pa visoko), logicka 0 je padajuca (prvo visoko, pa nisko). Start bit je 1.
 * Cijeli okvir traje 38 Te (34 poluperiode za start + 16 bita, 4 poluperiode stop).
 *
 * Nivoi su logicki (1 = linija visoko/mirno). Ako hardver invertuje signal, to rijesava gornji sloj.
 */
#define DALI_HALF_BITS 38
#define DALI_TE_US 417 /* 1/2400 s, zaokruzeno; tolerancija protokola je +-10% */

/* Adresni bajt: S bit (najnizi) = 0 -> direktna snaga luka (DAPC), 1 -> naredba. */
uint8_t dali_addr_short(uint8_t short_addr, int is_command); /* 0..63 */
uint8_t dali_addr_group(uint8_t group, int is_command);      /* 0..15 */
#define DALI_ADDR_BROADCAST_DAPC 0xFE
#define DALI_ADDR_BROADCAST_CMD 0xFF

/* Standardne naredbe (IEC 62386-102) koje saljemo uz S = 1. */
#define DALI_CMD_OFF 0x00
#define DALI_CMD_UP 0x01
#define DALI_CMD_DOWN 0x02
#define DALI_CMD_RECALL_MAX 0x05
#define DALI_CMD_RECALL_MIN 0x06

/*
 * Popunjava levels[DALI_HALF_BITS] nivoima linije po poluperiodama (0/1).
 * Vraca DALI_HALF_BITS, ili 0 ako je bafer NULL.
 */
size_t dali_encode_forward(uint8_t addr, uint8_t data, uint8_t levels[DALI_HALF_BITS]);

/* Procenat 0..100 -> DALI snaga luka 0 (ugasi) ili 1..254 (logaritamska kriva nije potrebna za zadatak). */
uint8_t dali_percent_to_level(uint8_t percent);

#endif /* DALI_FRAME_H */
