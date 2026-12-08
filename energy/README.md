# Podsistem: energetska efikasnost

Vlasnik: kolegica zaduzena za energetsku efikasnost.

Kod ide u **zajednicki firmver** kao modul `firmware/App/energy/` (vidi [`docs/architecture.md`](../docs/architecture.md), dio "Novi modul"). Ova mapa je za dokumentaciju podsistema (sheme, popis hardvera, napomene).

- MQTT namespace: `energija/`, `uniq_id` prefiks: `energija_`
- Pinove prvo upisi u [`docs/pinout.md`](../docs/pinout.md), pa tek onda u CubeMX.
- Prije prvog PR-a procitaj [`docs/mqtt-contract.md`](../docs/mqtt-contract.md) i [`CONTRIBUTING.md`](../CONTRIBUTING.md).
