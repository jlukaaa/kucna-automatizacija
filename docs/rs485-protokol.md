# RS-485 protokol (gateway <-> cvorovi)

Žični čvor (mini PCB, PIC24FJ64GA702 + SN65HVD72) razgovara sa gatewayem (STM32 ploča, RS485 2 click)
preko jedne parice, half-duplex. Protokol je master/slave: **samo master (gateway) počinje razmjenu**, čvor
odgovara tek kad ga pitaju. Tako se dva čvora nikad ne javljaju istovremeno i nije potrebna arbitraža.

Kôd: `common/lib/rs485_frame.c` (isti za STM32, PIC i testove na računaru). Simulator i probni master za
računar: `scripts/rs485_sim.py`.

## Fizički sloj

| | |
|---|---|
| Brzina | 115200 baud, 8N1 (transiver SN65HVD72 radi do 250 kbaud) |
| Smjer | DE i RE spojeni zajedno: visoko = slanje. Predajnik se uključuje prije prvog bajta, a isključuje tek poslije kraja zadnjeg bajta (zastavica „prijenos završen“, ne „bafer prazan“) |
| Kraj sabirnice | zatvarač 120 Ω (jumper JP1) samo na dva kraja kabla |

## Okvir

```
A5 | ADR | CMD | LEN | podaci (0..32) | CRC_L | CRC_H
```

| Polje | Značenje |
|---|---|
| `A5` | početak okvira |
| `ADR` | adresa čvora 1 do 127; `00` = svi (broadcast, bez odgovora). Odgovor nosi adresu čvora koji odgovara |
| `CMD` | naredba; odgovor je `CMD \| 0x80`, a greška `FF` |
| `LEN` | broj bajtova podataka (najviše 32) |
| `CRC` | CRC-16/MODBUS (poly `A001`, init `FFFF`) preko `ADR..podaci`, prvo niži bajt. Provjera: CRC od `123456789` je `4B37` |

Primjer, master pita čvor 2 za status: `A5 02 02 00 D1 60`.

Okvir se sastavlja bajt po bajt (`rs_parser_push`). Ako se usred okvira napravi pauza duža od oko **5 ms**,
primalac odbacuje nedovršeni okvir (`rs_parser_reset`) i traži sljedeći `A5`. `A5` smije biti i u podacima.
Okvir sa lošim CRC-om ili sa `LEN` većim od 32 se odbacuje bez odgovora; master to vidi kao istek vremena.

## Naredbe

| CMD | Naziv | Podaci zahtjeva | Podaci odgovora |
|---|---|---|---|
| `01` | PING | nema | tip čvora, verzija protokola (2 B) |
| `02` | READ | nema | status (8 B, ispod) |
| `03` | SET | izlaz, vrijednost 0/1 (2 B) | status (8 B), poslije promjene |
| `FF` | greška (odgovor) | | kod greške (1 B) |

Izlazi za SET: `0` statusna LED, `1` uključenje senzora pokreta (EN). Kodovi greške: `1` nepoznata naredba,
`2` pogrešna dužina, `3` nepoznat izlaz ili vrijednost. Greška ne mijenja stanje čvora.

Broadcast (`ADR = 00`) se izvršava (npr. SET LED na svim čvorovima), ali **nikad ne dobija odgovor**.

### Status (8 bajtova)

| Bajt | Polje |
|---|---|
| 0 | tip čvora (`01` = čvor sa Motion clickom) |
| 1 | zastavice: bit 0 pokret (izlaz senzora trenutno visok), bit 1 LED, bit 2 senzor uključen |
| 2 do 3 | brojač pokreta (uzlazne ivice izlaza od starta, little-endian, prelazi preko 65535) |
| 4 do 7 | vrijeme rada u sekundama (little-endian) |

Brojač postoji jer je PIR impuls kratak, a master pita tek jednom u sekundi: razlika brojača između dva
odgovora (`rs_events_delta`) kaže da li je bilo pokreta i među upitima, makar zastavica u trenutku upita bila 0.

## Vrijeme

| | |
|---|---|
| Odgovor čvora | 1 do 20 ms poslije zadnjeg bajta zahtjeva (master mora stići preći u prijem) |
| Istek kod mastera | 50 ms bez ispravnog odgovora = nema odgovora |
| Ciklus | master pita čvorove jedan po jedan, svaki najmanje jednom u sekundi |
| Čvor nedostupan | poslije 3 uzastopna isteka vremena |

## Predlog za Home Assistant (usvaja se uz master modul)

Master modul objavljuje po čvoru (primjer za adresu 2), u namespace-u komfora:

| Topic | Sadržaj |
|---|---|
| `komfor/rs485/2/motion` | `ON` kad je zastavica pokreta 1 ili je brojač porastao; `OFF` poslije kratkog zadržavanja |
| `komfor/rs485/2/online` | `ON` / `OFF` prema isteku vremena |
| `komfor/rs485/2/led/set` | komanda za statusnu LED (master šalje SET) |

Tačni topici i discovery poruke idu kroz `docs/mqtt-contract.md` kad se piše master modul.

## Kako se testira

- `make -C tests/c test`: CRC, parser (šum, pauza, pokvaren CRC i dužina), logika čvora i cijeli put zahtjev-odgovor.
- `pytest tests/py`: Python simulator daje iste bajtove kao C biblioteka (300 nasumičnih okvira).
- Sa USB-RS485 adapterom: `scripts/rs485_sim.py node --port /dev/ttyUSB0 --addr 2 --motion-every 10` glumi čvor
  (za probu mastera na Fusion ploči), a `master` režim pita pravi čvor (za probu PIC firmvera).
