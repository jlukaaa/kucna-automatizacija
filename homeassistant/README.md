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

Razlike su: Mosquitto slika je ista kao do sada (`eclipse-mosquitto`, bez fiksne verzije) i u brokeru je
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

## Dashboard

Zajednicki dashboard je u `dashboards/kucna-automatizacija.yaml` (pogledi: Pregled, Komfor, Sigurnost,
Energija) i uključuje se u HA kao YAML dashboard, pa ga mijenjamo preko PR-ova, a ne klikanjem u HA.
Svaki podsistem dodaje kartice u svoj pogled. Nazivi entiteta (`sensor.stm32_gateway_*`) nastaju od
imena uređaja iz discovery poruke; stvarne nazive vidiš ovako:

```bash
python3 -c "import json;[print(e['entity_id'],e['unique_id']) for e in json.load(open('/home/luka/ha/config/.storage/core.entity_registry'))['data']['entities'] if e['platform']=='mqtt']"
```

Uključivanje na laptopu (jednom):

```bash
cd ~/kucna-automatizacija
grep -n '^lovelace' ~/ha/config/configuration.yaml     # ako nešto ispiše, spoji ručno sa blokom ispod
mkdir -p ~/ha/dashboards
cp homeassistant/dashboards/*.yaml ~/ha/dashboards/
cp homeassistant/docker-compose.yml ~/ha/docker-compose.yml      # dodaje mount ./dashboards
cat >> ~/ha/config/configuration.yaml <<'EOF'

lovelace:
  dashboards:
    kucna-automatizacija:
      mode: yaml
      title: Kućna automatizacija
      icon: mdi:home-automation
      show_in_sidebar: true
      filename: dashboards/kucna-automatizacija.yaml
EOF
cd ~/ha && docker compose up -d
```

Poslije izmjene dashboard fajla u repou: `cp homeassistant/dashboards/*.yaml ~/ha/dashboards/` i osvježi stranicu u browseru.

## Cisto pokretanje (novi laptop)

```bash
cd homeassistant
docker compose up -d
```

Home Assistant se otvara na `http://localhost:8123`; MQTT integraciju dodaj u
*Settings -> Devices & services -> Add integration -> MQTT* sa brokerom `localhost`, port `1883`.
