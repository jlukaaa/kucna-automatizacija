# Home Assistant + Mosquitto

Postavka na laptopu (Debian, Docker): Mosquitto broker na portu 1883 i Home Assistant (mrezni
rezim `host`). Ploca se spaja na `192.168.50.1:1883` (vidi `docs/ethernet-setup.md`).

Automatizacije izmedju podsistema (npr. alarm -> svjetla, energija -> grijanje) idu **ovdje**
(u HA), ne direktno izmedju ploca.

## Datoteke

| Fajl | Namjena |
|---|---|
| `docker-compose.yml` | oba kontejnera, isti raspored direktorijuma kao u `~/ha` na laptopu |
| `mosquitto/config/mosquitto.conf` | konfiguracija brokera (anonimni pristup samo za lokalnu mrezu) |

Direktorijumi `config/` (HA konfiguracija) i `mosquitto/data/` se prave pri pokretanju, nisu
u repou i ne smiju se komitovati (`.gitignore`).

## Preuzimanje postojece postavke (`~/ha`)

Kontejneri koji vec rade su napravljeni iz `~/ha/docker-compose.yml`. Fajlovi iz repoa imaju isti
raspored (`./config`, `./mosquitto/config`, `./mosquitto/data`), pa se podaci i HA uredjaji ne dira.

```bash
cd ~/kucna-automatizacija
diff -u ~/ha/docker-compose.yml homeassistant/docker-compose.yml
diff -u ~/ha/mosquitto/config/mosquitto.conf homeassistant/mosquitto/config/mosquitto.conf
```

Razlike su: Mosquitto slika ima fiksnu verziju (`2.1.2`, ista koja vec radi) i u brokeru je
ukljucena `persistence` (retained poruke, npr. HA discovery, prezive restart brokera). Ako je
razlika prihvatljiva:

```bash
cp homeassistant/docker-compose.yml ~/ha/docker-compose.yml
cp homeassistant/mosquitto/config/mosquitto.conf ~/ha/mosquitto/config/mosquitto.conf
cd ~/ha
docker compose config -q && docker compose up -d
docker logs --tail 20 mosquitto
```

`docker compose up -d` ponovo napravi samo kontejner ciji se opis promijenio; podaci ostaju jer su
u direktorijumima na disku. Ako log brokera javi da ne moze pisati `mosquitto.db`, popravi
vlasnika direktorijuma (`sudo chown -R 1883:1883 ~/ha/mosquitto/data`) i restartuj broker.

## Provjera

```bash
docker ps --format '{{.Names}}\t{{.Image}}\t{{.Ports}}'
docker exec mosquitto mosquitto_sub -t 'komfor/#' -v
docker exec mosquitto mosquitto_sub -t 'homeassistant/#' -v
```

HA koristi mrezu domacina, pa se u MQTT integraciji broker upisuje kao `localhost`, port `1883`.

## Cisto pokretanje (novi laptop)

```bash
cd homeassistant
docker compose up -d
```

Home Assistant se otvara na `http://localhost:8123`; MQTT integraciju dodaj u
*Settings -> Devices & services -> Add integration -> MQTT* sa brokerom `localhost`, port `1883`.
