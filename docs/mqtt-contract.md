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

| Cvor | Adresa |
|---|---|
| Laptop (broker, HA) | `192.168.50.1` |
| STM32 komfor | `192.168.50.2` |
| STM32 sigurnost | `192.168.50.3` (prijedlog) |
| STM32 energija | `192.168.50.4` (prijedlog) |

Tri ploce na jednu mrezu karticu laptopa traze Ethernet switch.

## Stari identifikatori

`stm32_led` i `stm32_uptime` (komfor) su nastali prije ovog ugovora. Dozvoljeni su preko `tests/py/legacy_uniq_ids.txt` dok se ne preimenuju u `komfor_*`; preimenovanje pravi nove entitete u HA, pa treba obrisati stari uredjaj i stare retained `config` poruke (`mosquitto_pub -r -n -t homeassistant/switch/stm32_led/config`).
