# Kućna automatizacija

[![CI](https://github.com/jlukaaa/kucna-automatizacija/actions/workflows/ci.yml/badge.svg?branch=dev)](https://github.com/jlukaaa/kucna-automatizacija/actions/workflows/ci.yml)

Zajednički projekat iz predmeta *Kućna automatizacija* (ETF, Univerzitet u Banjoj Luci). Tri podsistema su moduli jednog firmvera na jednoj STM32 ploči, a ploča razgovara s MQTT brokerom i Home Assistantom na laptopu.

| Podsistem | Dokumentacija | Modul u firmveru | MQTT namespace | Vlasnik |
|---|---|---|---|---|
| Komfor | [`comfort/`](comfort/) | `firmware/App/comfort/` | `komfor/` | Luka Jovetić |
| Sigurnost | [`security/`](security/) | `firmware/App/security/` | `sigurnost/` | kolega |
| Energetska efikasnost | [`energy/`](energy/) | `firmware/App/energy/` | `energija/` | kolegica |

```mermaid
flowchart LR
  subgraph L["Laptop (Docker)"]
    MQ[(Mosquitto :1883)]
    HA[Home Assistant]
  end
  B["STM32 (jedan firmver)<br/>moduli: komfor, sigurnost, energija"] -- Ethernet --- MQ
  MQ --- HA
```

## Struktura

```
firmware/                       jedan firmver (CubeMX Makefile projekat); moduli u firmware/App/<podsistem>/
comfort/  security/  energy/    dokumentacija podsistema (sheme, hardver, napomene)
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
make -C firmware -j4            # firmver (arm-none-eabi-gcc)
```

Pokretanje cijelog sistema korak po korak: [`docs/run-system.md`](docs/run-system.md).

Scenario i checklista za završnu demonstraciju: [`docs/demo-scenario.md`](docs/demo-scenario.md).
Kako radimo (grane, PR-ovi, commit poruke, izdanja): [`CONTRIBUTING.md`](CONTRIBUTING.md).
MQTT pravila koja moraju postovati sva tri podsistema: [`docs/mqtt-contract.md`](docs/mqtt-contract.md).
