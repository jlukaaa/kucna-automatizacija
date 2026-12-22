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

## Jedan firmver, jedan klijent (#37)

Pravila 1 i 2 gore opisuju klijent po podsistemu. Firmver na `dev` je vec jedan program sa jednim MQTT klijentom (`App/core/mqtt_app.c`) i modulima komfor i energija (`App/app.c`), pa ugovor treba uskladiti sa kodom. Ovaj odjeljak opisuje stanje danas, problem koji iz toga proizlazi i **prijedlog koji moraju odobriti sva tri clana tima** prije izmjene koda i testova.

### Stanje danas (`dev`)

| Sta | Kako je u kodu |
|---|---|
| `client_id` | jedan, `stm32-komfor`, u `mqtt_app.c` |
| LWT | jedan, na `komfor/status` (`offline`, retained) |
| `online` | `mqtt_app` objavi `komfor/status` = `online` pri svakom spajanju; modul energija sam objavi `energija/status` = `online` poslije `on_ready` |
| `avty_t` | `<ns>/status` u svakoj discovery poruci (provjerava `tests/py`) |
| IP / MAC | jedna adresa za cijeli firmver: `192.168.50.2`, MAC zadnji bajt `0x02` (`lwip.c`, `ethernetif.c`) |

Posljedice:

1. **Zastarjela dostupnost.** Jedan klijent ima samo jedan LWT. Kad ploca ostane bez struje ili veze, broker objavi `offline` samo na `komfor/status`. `energija/status` ostaje retained `online`, pa Home Assistant i dalje prikazuje entitete energije kao dostupne iako ploca ne radi. Isto ce vrijediti za sigurnost cim dobije svoj `<ns>/status`.
2. **Sudar pri flashu na drugu plocu.** Dok svaki clan testira na svojoj ploci, svi flashuju isti firmver. Druga ploca sa nepromijenjenim `client_id`, IP i MAC adresom izbacuje prvu s brokera. Prije flasha na drugu plocu lokalno (bez commita) treba promijeniti `client_id` u `mqtt_app.c`, zadnji bajt MAC adrese u `ethernetif.c` i IP u `lwip.c`, prema tabeli u odjeljku *IP plan*.

### Prijedlog (ciljno stanje)

| Odluka | Prijedlog | Razlog |
|---|---|---|
| `client_id` | `stm32-kuca` | jedan firmver, jedan klijent |
| LWT i status topic | `kuca/status` (`offline` / `online`, retained) | jedna ploca ima jednu dostupnost; nema zastarjelih statusa |
| Ko objavljuje `online` | samo `mqtt_app` pri spajanju; moduli ne objavljuju nikakav `*/status` | modul ne moze znati da je ploca nestala |
| `avty_t` u svim discovery porukama | `kuca/status` | jedna vrijednost za sve entitete |
| Namespace-ovi, prefiksi `uniq_id`, topici entiteta | **ostaju** (`komfor/`, `sigurnost/`, `energija/`) | vlasnistvo nad topicima ostaje po podsistemu |

Odbacena varijanta: zadrzati `<ns>/status` po podsistemu. Jedan klijent ne moze imati tri LWT-a, pa bi dva statusa objavljivali moduli (problem 1 gore), ili bi svaki entitet morao imati listu dostupnosti (`availability` + `availability_mode: all`), sto komplikuje svaku discovery poruku, a ne donosi nista jer se moduli ne mogu zasebno ugasiti.

Prijelaz (jedan PR, jer promjena mora biti atomarna):

1. `mqtt_app.c`: `client_id`, LWT i `online` na jednom mjestu (konstante na vrhu fajla).
2. `avty_t` u svim discovery makroima (vidi `grep avty_t firmware/App`, u `comfort/` i `energy/`); modul energija prestaje objavljivati `energija/status`. Poruke postaju 2 B kraće (`kuca/status` umjesto `komfor/status`), pa stanu u bafer.
3. `tests/py/contract.py` i fixture: pravilo `avty_t == <ns>/status` postaje `avty_t == kuca/status`; test jedinstvenosti `client_id` ostaje.
4. Ovaj ugovor: pravila 1 i 2 i tabela *Namespace-ovi* (kolona *Status topic*).
5. Poslije spajanja svi povuku `dev` i flashuju; stare retained statuse treba obrisati da ne ostanu u brokeru:
   ```
   docker exec mosquitto mosquitto_pub -r -n -t komfor/status
   docker exec mosquitto mosquitto_pub -r -n -t energija/status
   ```

Sigurnost od pocetka koristi `kuca/status`, pa nema sta da se mijenja kad njen modul stigne.

### Ogranicenja zajednickog sloja (vrijede za sve module)

Provjereno u `mqtt_app.c`; svaki modul ih mora postovati.

- **Izlazni bafer je 256 B:** topic + payload jedne discovery poruke mora stati u oko 240 B (ventilator je trenutno na 239 B). Duze se ne objavljuje.
- **Redoslijed poslije spajanja:** prvo sve pretplate, pa sve discovery poruke, **jedna na 300 ms**, i tek onda `on_ready` svakog modula. Vrijeme do spremnosti je (broj pretplata + broj discovery poruka svih modula) × 0,3 s, a brojevi se čitaju iz nizova `subscriptions` i `discovery` u modulima; svaki novi entitet ili pretplata dodaje 0,3 s.
- **Jedna objava po prolazu petlje:** `mqtt_app_publish` vraca 0 kad nije spojeno ili nema mjesta u baferu. Modul tada pokusava u sljedecem prolazu, a ne u petlji.
- **Dolazne poruke:** topic mora biti kraci od 64 B, a payload se ne slaze iz fragmenata (komande su `ON`/`OFF`, postotak, kratak tekst). `on_message` modula se zove redom dok jedan ne vrati 1, pa modul vraca 1 **samo za svoje topice** i 0 za sve ostalo.
- **`on_ready`:** zove se poslije svake ponovne konekcije za sve module; tu se objavljuje pocetno stanje.
- **Bez blokiranja:** moduli ne smiju koristiti `HAL_Delay` ni duge petlje (vidi `app_module.h`), jer sva tri dijele jednu glavnu petlju i jednu vezu (`keep_alive` je 30 s).

## IP plan

Mreza `192.168.50.0/24`, staticna IP adresa (DHCP je iskljucen u firmveru). Gateway u firmveru je laptop (`192.168.50.1`); ploca ne izlazi na internet, `enp7s0` sluzi samo za ploce.

| Cvor | Adresa | `client_id` | MAC (plan) | Status |
|---|---|---|---|---|
| Laptop (broker `:1883`, HA `:8123`) | `192.168.50.1/24` (`enp7s0`) | - | - | radi |
| STM32 komfor | `192.168.50.2` | `stm32-komfor` | `00:80:E1:00:00:02` | radi |
| STM32 sigurnost | `192.168.50.3` (prijedlog) | `stm32-sigurnost` | `00:80:E1:00:00:03` | prijedlog |
| STM32 energija | `192.168.50.4` (prijedlog) | `stm32-energija` | `00:80:E1:00:00:04` | prijedlog |

- **Veza:** dok svaki podsistem radi na svojoj ploci, sve tri ploce i laptop idu na isti Ethernet switch (laptop ima jednu karticu za ploce). Poslije integracije ostaje jedna ploca (`192.168.50.2`), pa switch nije potreban i dovoljan je jedan kabl ploca-laptop.
- **IP adresa ploce** je u CubeMX-u (`LWIP.IP_ADDRESS`, `firmware/komfor.ioc`); adresa brokera je u `App/core/mqtt_app.c` (`APP_BROKER_A..D`).
- **MAC adresa mora biti jedinstvena.** CubeMX generise isti MAC (`00:80:E1:00:00:00`) za svaku ploču; dvije ploce sa istim MAC-om na istom switchu ne mogu raditi istovremeno. Zadnji bajt se postavlja u `firmware/LWIP/Target/ethernetif.c`, u bloku `USER CODE BEGIN MACADDRESS` (CubeMX ga ne prepisuje), i jednak je zadnjem bajtu IP adrese (tabela gore). Komfor ploca koristi `...:02`; kolege postavljaju `0x03` (sigurnost) i `0x04` (energija) na isto mjesto.
- **Port-ovi:** `1883` (MQTT, Mosquitto), `8123` (Home Assistant).
- **Sigurnost:** broker dopusta anonimni pristup, pa ga ne izlazi izvan laboratorijske mreze (vidi `homeassistant/mosquitto/config/mosquitto.conf`).
- **Postavka laptopa i komande za provjeru:** `docs/ethernet-setup.md`.
