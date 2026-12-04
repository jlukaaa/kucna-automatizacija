# Testiranje

| Nivo | Gdje | Sta hvata | Pokretanje |
|---|---|---|---|
| Lint | CI job *Lint* | YAML/shell greske, neispravan compose | `yamllint .`, `shellcheck scripts/*.sh` |
| C unit testovi | `tests/c`, kod u `common/lib` | logika bez hardvera (konverzije, formatiranje) | `make -C tests/c test` |
| MQTT ugovor | `tests/py` | neispravan discovery JSON, pogresan namespace, duplikati `uniq_id`/`client_id` | `pytest tests/py -v` |
| Build firmvera | CI job *Firmware build* | greske kompajliranja svakog podsistema | `make -C <podsistem>/firmware -j4` |
| Na hardveru | rucno, potvrda u PR-u | Ethernet, senzori, aktuatori, HA | lista u PR sablonu |

Pravilo: sto god se moze izdvojiti iz HAL-a (racunanje, formatiranje, parsiranje) ide u `common/lib` s testom u `tests/c`, jer se samo to moze automatski testirati bez ploce.

Test protiv zivog brokera (opcionalno, rucno): `mosquitto_sub -t 'homeassistant/#' -v` i `mosquitto_sub -t 'komfor/#' -v`.
