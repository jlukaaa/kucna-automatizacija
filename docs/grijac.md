# Grijac na releju (komfor, samostalna maketa)

Grijac od 12 V (oko 0,2 A, napravljen za autoutičnicu) prekida relej JQC-3FF-S-Z (zavojnica 12 V, kontakti 10 A pri
28 V DC) koji upravlja firmver `App/comfort/heater.c`. Regulacija je termostat u `common/lib/thermostat.c`
(testira se na racunaru: `make -C tests/c test`).

Kad se maketa spoji u jedan sistem, relejem grijanja upravlja **samo energija** (`rezimi-rada.md`, pravilo 5), pa
ovaj modul ostaje za samostalno testiranje komfora.

## Spajanje

Relej se odlemi sa NE555 modula (modul nema logicki ulaz). Nozice se nadju multimetrom: zavojnica je par sa oko
400 Ω izmedju nozica, a od ostale tri COM i NC provode dok relej miruje.

```
HEATER_PIN (PD1) --[1 kΩ]-- baza BC337
                  baza --[10 kΩ]-- GND        (relej ne klikne pri resetu i flesanju)
                  emiter BC337 -- GND         (zajednicka masa sa 12 V adapterom)
+12 V --- zavojnica releja --- kolektor BC337
          1N4007 preko zavojnice: katoda na +12 V, anoda na kolektor
+12 V --[osigurac 1-2 A]-- COM;   NO --- grijac;   drugi kraj grijaca --- GND adaptera
```

- Adapter daje i do 20 A, pa osigurac na grani grijaca je obavezan (zica ne smije postati osigurac).
- Grijac drzati dalje od stiropora (topi se i gori), na nezapaljivoj podlozi.
- Pin PD1 mijenja se u `heater.h` (`HEATER_PORT`, `HEATER_PIN`); novi pin prvo upisati u `pinout.md`.

## Home Assistant

| Entitet | Topic (komanda / stanje) | Znacenje |
|---|---|---|
| Grijac (switch) | `komfor/heater/set` / `komfor/heater` | ON ukljucuje regulaciju, OFF je gasi |
| Grijac cilj C (number) | `komfor/heater/tgt/set` / `komfor/heater/tgt` | cilj 15..35 °C, korak 0,5 (`22`, `22.5` ili `22,5`) |
| Grijac relej (binary_sensor) | `komfor/heater/relay` | stvarno stanje releja (grije / ne grije) |
| Hladjenje (switch) | `komfor/cooling/set` / `komfor/cooling` | ON ukljucuje hladjenje ventilatorom oko istog cilja |

Temperaturu daje sobni senzor (`komfor/room_temp`, HS3001). Poslije pokretanja je regulacija uvijek **iskljucena**.

## Regulacija i zastite

| Parametar | Vrijednost | Znacenje |
|---|---|---|
| Cilj | 22 °C (podrazumijevano) | relej se gasi kad temperatura dostigne cilj |
| Histereza | 0,5 °C | relej se pali kad je temperatura <= cilj - 0,5 °C |
| Najkrace uklj. / isklj. | 10 s / 10 s | relej se ne "mlati" oko cilja |
| Najduze neprekidno uklj. | 30 min | zatim gasenje i pauza od 10 s |
| Sigurnosna granica | 40 °C | na ili iznad nje je relej uvijek ugasen |
| Nema senzora ili je zastario | | relej se gasi odmah |

Zastite (gasenje regulacije, nestanak senzora, sigurnosna granica) djeluju odmah, bez cekanja minimalnih vremena.
Regulacija je lokalna: ako nestane MQTT veze, grijac nastavlja po zadnjem cilju, uz iste zastite (otvoreno pitanje 5
u `rezimi-rada.md`).

## Grijanje i hladjenje oko cilja (+- 0,5 °C)

Uz istu ciljnu temperaturu radi i hladjenje ventilatorom (prekidac **Hladjenje**), pa se sa oba ukljucena temperatura drzi u pojasu cilj +- 0,5 °C:

| Temperatura | Grijac | Ventilator |
|---|---|---|
| <= cilj - 0,5 | ukljuci | iskljucen |
| izmedju cilj - 0,5 i cilj | drzi stanje (gasi na cilju) | iskljucen |
| izmedju cilj i cilj + 0,5 | iskljucen | drzi stanje (gasi na cilju) |
| >= cilj + 0,5 | iskljucen (odmah) | ukljuci |

- Grijac i ventilator nikad ne rade istovremeno: dok ventilator hladi, grijac je zabranjen i relej pada odmah.
- Brzina hladjenja je zadnja zadana brzina ventilatora (`komfor/fan/pct/set`, podrazumijevano 100 %). Dok je **Hladjenje** ukljuceno, ventilatorom upravlja ono: pali ga i gasi prema temperaturi.
- Bez ispravnog ocitanja temperature ventilator se gasi (kao i grijac).
- Ventilator nema mehanicke kontakte, pa nema najkraceg vremena rada.

## Provjera redom

1. Prije spajanja grijaca: 12 V na zavojnicu, relej klikne kad je regulacija ukljucena, a temperatura ispod cilja.
2. Multimetrom provjeriti da NO provodi sa COM samo dok relej drzi.
3. Tek onda spojiti grijac preko osiguraca. U HA ukljuciti "Grijac" i postaviti cilj iznad sobne temperature.
4. Odspojiti senzor (I2C kabl): relej se mora ugasiti.
