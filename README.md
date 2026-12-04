# Kućna automatizacija

[![CI](https://github.com/jlukaaa/kucna-automatizacija/actions/workflows/ci.yml/badge.svg?branch=dev)](https://github.com/jlukaaa/kucna-automatizacija/actions/workflows/ci.yml)

Zajednički projekat iz predmeta *Kućna automatizacija* (ETF, Univerzitet u Banjoj Luci). Tri podsistema rade na zasebnim STM32 gateway pločama, a svi razgovaraju s istim MQTT brokerom i Home Assistantom na laptopu.

| Podsistem | Folder | MQTT namespace | Vlasnik |
|---|---|---|---|
| Komfor | [`comfort/`](comfort/) | `komfor/` | Luka Jovetić |
| Sigurnost | [`security/`](security/) | `sigurnost/` | kolega |
| Energetska efikasnost | [`energy/`](energy/) | `energija/` | kolegica |

```mermaid
flowchart LR
  subgraph L["Laptop (Docker)"]
    MQ[(Mosquitto :1883)]
    HA[Home Assistant]
  end
  C[STM32 komfor] --- SW{{Ethernet switch}}
  S[STM32 sigurnost] --- SW
  E[STM32 energija] --- SW
  SW --- MQ
  MQ --- HA
```

## Struktura

```
comfort/  security/  energy/    firmver po podsistemu (CubeMX Makefile projekti u firmware/)
common/lib/                     zajednicki C kod bez zavisnosti od HAL-a (testira se na racunaru)
homeassistant/                  docker-compose, Mosquitto konfiguracija
docs/                           arhitektura, MQTT ugovor, testiranje
tests/                          C unit testovi (tests/c) i provjera MQTT ugovora (tests/py)
scripts/                        bootstrap-github.sh (jednokratno podesavanje repoa)
.github/                        workflow-i, sabloni, pravila grana
```

## Brzi start

```bash
make -C tests/c test            # C unit testovi (gcc)
pip install -r tests/requirements.txt && pytest tests/py -v
make -C comfort/firmware -j4    # firmver (arm-none-eabi-gcc)
```

Kako radimo (grane, PR-ovi, commit poruke, izdanja): [`CONTRIBUTING.md`](CONTRIBUTING.md).
MQTT pravila koja moraju postovati sva tri podsistema: [`docs/mqtt-contract.md`](docs/mqtt-contract.md).
