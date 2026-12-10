/*
 * Zigbee most: dva Ebyte E18-MS1PA2-IPX modula na mikroBUS adapterima, UART <-> MQTT.
 *   zb1: socket 2, USART2 (PD6 RX / PD5 TX)
 *   zb2: socket 4, USART6 (PC7 RX / PC6 TX)
 * UART 115200 8N1. Modul je "prozirni": sve sto stigne sa UART-a objavi se u MQTT kao
 * "heks | tekst" (komfor/zigbee/zbN/rx), a sve sto se posalje na komfor/zigbee/zbN/tx (heks bajtovi)
 * ili komfor/zigbee/zbN/txt (tekst) ide na UART. Uloga modula (koordinator / terminal) se
 * podesava komandama Ebyte protokola, ovaj sloj ih samo prenosi.
 */
#ifndef ZIGBEE_H
#define ZIGBEE_H

#include <stdint.h>

/* Discovery: poslednji primljeni paket svakog modula (JSON se provjerava u tests/py). */
#define CFG_ZB1_RX "{\"name\":\"Zigbee 1 prijem\",\"uniq_id\":\"komfor_zb1_rx\",\"stat_t\":\"komfor/zigbee/zb1/rx\"," \
                   "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_ZB2_RX "{\"name\":\"Zigbee 2 prijem\",\"uniq_id\":\"komfor_zb2_rx\",\"stat_t\":\"komfor/zigbee/zb2/rx\"," \
                   "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

/* Pretplate koje ovaj sloj obraduje (vidi zigbee_on_message). */
#define ZIGBEE_SUBSCRIPTIONS \
  "komfor/zigbee/zb1/tx", "komfor/zigbee/zb1/txt", "komfor/zigbee/zb2/tx", "komfor/zigbee/zb2/txt"
#define ZIGBEE_SUBSCRIPTION_COUNT 4

/* Pokrece prijem na oba UART-a (UART-i moraju biti inicijalizovani u CubeMX-u, sa prekidom). */
void zigbee_init(void);

/* Svaki prolaz petlje: sastavlja pakete iz primljenih bajtova (bez blokiranja). */
void zigbee_process(uint32_t now_ms);

/*
 * Pokusava objaviti jedan gotov paket. Vraca 1 ako je nesto poslano (pozivalac tada preskace
 * ostale objave u ovom prolazu zbog malog lwIP bafera), inace 0.
 */
int zigbee_publish_pending(void);

/* MQTT poruka za ovaj sloj: vraca 1 ako je topic njegov (poruka obradjena ili odbacena). */
int zigbee_on_message(const char *topic, const uint8_t *data, uint16_t len);

#endif /* ZIGBEE_H */
