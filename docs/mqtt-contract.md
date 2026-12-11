# MQTT ugovor

Jedan broker (Mosquitto, `192.168.50.1:1883`), tri podsistema. Pravila ispod provjerava `tests/py` nad izvornim kodom firmvera (`firmware/App/**/*.c`).

## Namespace-ovi

| Podsistem | Prefiks topica | `uniq_id` prefiks | Status topic |
|---|---|---|---|
| komfor | `komfor/` | `komfor_` | `komfor/status` |
| sigurnost | `sigurnost/` | `sigurnost_` | `sigurnost/status` |
| energija | `energija/` | `energija_` | `energija/status` |

Podsistem smije objavljivati i slusati samo topice **svog** namespace-a. Komunikacija izmedju podsistema ide preko Home Assistant automatizacija, ne direktno izmedju ploca.

## Pravila

1. **`client_id` je jedinstven** (`stm32-komfor`, `stm32-sigurnost`, `stm32-energija`). Dva klijenta s istim ID-em se medjusobno izbacuju s brokera.
2. **Dostupnost:** LWT na `<ns>/status`, payload `offline`, retained; po spajanju se objavljuje `online`, retained. Svaki discovery payload ima `avty_t` = `<ns>/status`.
3. **Topici:** `<ns>/<uredjaj>/<entitet>/state` (ploca objavljuje), `<ns>/<uredjaj>/<entitet>/set` (ploca slusa). Primjer koji vec radi: `komfor/led/set`, `komfor/led/state`.
4. **Payload:** binarno `ON`/`OFF`; brojevi kao obican tekst s tackom (`23.456`); sve slozeno kao JSON.
5. **Retain:** `state` topici za stanja koja se ne mijenjaju cesto (prekidaci) i svi `config` topici su retained; mjerenja (temperatura, uptime) nisu.
6. **Discovery:** `homeassistant/<komponenta>/<uniq_id>/config`, retained, JSON s kljucevima `name`, `uniq_id`, `stat_t` i/ili `cmd_t`, `avty_t`, `dev.ids`. Objekat `dev` grupise entitete jedne ploce.
7. Veliki payload-i se objavljuju jedan po jedan (lwIP MQTT izlazni bafer je 256 B).

## IP plan

Mreza `192.168.50.0/24`, staticna IP adresa (DHCP je iskljucen u firmveru). Gateway u firmveru je laptop (`192.168.50.1`); ploca ne izlazi na internet, `enp7s0` sluzi samo za ploce.

| Cvor | Adresa | `client_id` | MAC (plan) | Status |
|---|---|---|---|---|
| Laptop (broker `:1883`, HA `:8123`) | `192.168.50.1/24` (`enp7s0`) | - | - | radi |
| STM32 komfor | `192.168.50.2` | `stm32-komfor` | `00:80:E1:00:00:02` | radi (MAC je jos `...:00`) |
| STM32 sigurnost | `192.168.50.3` (prijedlog) | `stm32-sigurnost` | `00:80:E1:00:00:03` | prijedlog |
| STM32 energija | `192.168.50.4` (prijedlog) | `stm32-energija` | `00:80:E1:00:00:04` | prijedlog |

- **Veza:** dok svaki podsistem radi na svojoj ploci, sve tri ploce i laptop idu na isti Ethernet switch (laptop ima jednu karticu za ploce). Poslije integracije ostaje jedna ploca (`192.168.50.2`), pa switch nije potreban i dovoljan je jedan kabl ploca-laptop.
- **IP adresa ploce** je u CubeMX-u (`LWIP.IP_ADDRESS`, `firmware/komfor.ioc`); adresa brokera je u `App/core/mqtt_app.c` (`APP_BROKER_A..D`).
- **MAC adresa mora biti jedinstvena.** CubeMX generise isti MAC (`00:80:E1:00:00:00`) za svaku ploču; dvije ploce sa istim MAC-om na istom switchu ne mogu raditi istovremeno. Zadnji bajt postavi prema zadnjem broju IP adrese (tabela gore): u CubeMX-u *ETH -> Parameter Settings -> Ethernet MAC Address* (ili `MACAddr[5]` u `LWIP/Target/ethernetif.c`, koji CubeMX ponovo generise). Komfor ploca jos koristi `...:00`, pa ga treba promijeniti prije nego se druge ploce spoje na isti switch.
- **Port-ovi:** `1883` (MQTT, Mosquitto), `8123` (Home Assistant).
- **Sigurnost:** broker dopusta anonimni pristup, pa ga ne izlazi izvan laboratorijske mreze (vidi `homeassistant/mosquitto/config/mosquitto.conf`).
- **Postavka laptopa i komande za provjeru:** `docs/ethernet-setup.md`.

## Stari identifikatori

`stm32_led` i `stm32_uptime` (komfor) su nastali prije ovog ugovora. Dozvoljeni su preko `tests/py/legacy_uniq_ids.txt` dok se ne preimenuju u `komfor_*`; preimenovanje pravi nove entitete u HA, pa treba obrisati stari uredjaj i stare retained `config` poruke (`mosquitto_pub -r -n -t homeassistant/switch/stm32_led/config`).
