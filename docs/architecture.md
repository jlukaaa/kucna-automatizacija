# Arhitektura

Cilj je da sva tri podsistema rade na **jednoj ploci** (jedan firmver), a svaki
podsistem je poseban modul u `App/`. Dok se razvija, svaki podsistem radi na svojoj
ploci (vlastiti `client_id`, MAC i IP, vidi `mqtt-contract.md`); spajanje u jedan firmver
je zadnji korak (#37).

```mermaid
flowchart LR
  subgraph L["Laptop (Debian, Docker)"]
    MQ[(Mosquitto)]
    HA[Home Assistant]
  end
  subgraph B["STM32F407 (jedan firmver)"]
    C["modul komfor"]
    S["modul sigurnost"]
    E["modul energija"]
    M["mqtt_app (jedan MQTT klijent)"]
    C --- M
    S --- M
    E --- M
  end
  M -- "Ethernet, lwIP, MQTT" --- MQ
  MQ --- HA
```

- Ploca je **gateway**: cita senzore, upravlja aktuatorima i govori MQTT. Svaki podsistem koristi svoj namespace (`komfor/`, `sigurnost/`, `energija/`), vidi `mqtt-contract.md`.
- Home Assistant dobija uredjaje automatski preko MQTT discovery-ja i sadrzi automatizacije izmedju podsistema.
- Komfor: Ethernet RMII + LAN8720A, MCO1 (PA8) daje 50 MHz referentni takt PHY-u, MQTT klijent nad lwIP-om. Detalji takta i registara su u issue-ima i `comfort/README.md`.
- Sigurnost i energija: *popuniti kad se utvrdi hardver i interfejsi.*

## Struktura firmvera (`firmware/`)

```
Core/            CubeMX (main.c ima samo pozive app_init() i app_process())
App/app.c        lista modula, poziva init() i process()
App/core/        zajednicki MQTT sloj: mqtt_app.c/h, interfejs modula app_module.h
App/comfort/     modul komfor (LED, uptime, temperatura, tasteri)
App/security/    modul sigurnost (vlasnik: Matija Mirković)
App/energy/      modul energetska efikasnost (vlasnica: Anđela Laketa)
../common/lib    logika bez HAL-a (unit testovi na PC-u)
```

Modul je struktura `app_module_t` (vidi `App/core/app_module.h`):

| Polje | Sta radi |
|---|---|
| `init()` | jednom pri startu |
| `process(now_ms)` | svaki prolaz glavne petlje, bez blokiranja (nema `HAL_Delay`) |
| `discovery[]` | Home Assistant discovery poruke modula |
| `subscriptions[]` | topici na koje se modul pretplacuje |
| `on_message()` | dolazna komanda, vraca 1 ako ju je obradio |
| `on_ready()` | jednom poslije svake (re)konekcije, ovdje se objavljuje pocetno stanje |

Modul **ne drzi MQTT klijent**: objavljuje preko `mqtt_app_publish()`. Zajednicki sloj
salje pretplate i discovery poruke jednu po jednu (razmak 300 ms, lwIP MQTT izlazni
bafer je 256 B), pa tek onda poziva `on_ready()`.

### Novi modul (npr. sigurnost)
1. Napraviti `App/security/security.c/h` sa `const app_module_t security_module`.
2. Dodati ga u listu `modules[]` u `App/app.c`.
3. Dodati `.c` fajl i putanju u liste u `scripts/patch-makefile.sh` i pokrenuti ga na Makefile-u
   (`scripts/patch-makefile.sh firmware/Makefile`), jer CubeMX prepisuje Makefile.
4. Topici i `uniq_id` ostaju u namespace-u podsistema (provjerava `tests/py`).
