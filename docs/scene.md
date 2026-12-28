# Scene komfora

Scena je skup postavki koje se postave jednim izborom u Home Assistantu (entitet **Scena**, `select`):
ciljna temperatura, nivo DALI svjetla i nivo LED trake. Tabela je u `common/lib/scene.c`, a testira se na racunaru
(`make -C tests/c test`).

| Scena | Cilj temperature | DALI | LED traka |
|---|---|---|---|
| Dan | 28 °C | 100 % | 100 % |
| Vecer | 30 °C | 40 % | 40 % |
| Film | 28 °C | ugasen | 15 % |
| Noc | 26 °C | ugasen | 5 % |
| Odsutan | 25 °C | ugasen | ugasena |

Dok nema DALI svjetiljke, traka je jedino svjetlo, pa prati isti nivo kao DALI (kad DALI stigne, traka postaje akcent).
Ciljevi temperature su podignuti (25-30 °C) jer je maketa u sobi, pa sobna temperatura ne pada do 17-22 °C; u pravoj kuci bi bili 17-23 °C.
Vrijednosti su prijedlog i mijenjaju se u `common/lib/scene.c` (imena moraju ostati ista u `options` u
`firmware/App/comfort/scene_cfg.h`; provjerava `tests/py/test_scene_options.py`).

## Ponasanje

- Izbor scene postavlja cilj temperature, nivo DALI-ja i trake odjednom. Stanje se objavljuje na `komfor/scene`
  (bez retain, jer ploca poslije reseta nema izabranu scenu).
- Scena **ne ukljucuje** regulaciju: prekidaci Grijac i Hladjenje ostaju kako ih je korisnik postavio (poslije
  reseta su iskljuceni). Scena samo mijenja cilj.
- Poslije izbora scene ruzne promjene (DALI, traka, cilj temperature) rade normalno i scena ih ne prepisuje, sve dok
  se scena ponovo ne izabere. Prikaz izabrane scene u HA ne prati te promjene.
- Nepoznato ime scene se ignorise.
- Ventilator nije dio scene (njime upravlja hladjenje ili ruka).

## Topici

| Entitet | Topic (komanda / stanje) |
|---|---|
| Scena (select) | `komfor/scene/set` / `komfor/scene` |

Rucni test: `docker exec mosquitto mosquitto_pub -t komfor/scene/set -m Film`
