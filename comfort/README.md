# Podsistem: komfor

Gateway ploča **MikroE Fusion for STM32 v8** sa karticom **SiBRAIN za STM32F407ZG** (STM32F407ZGT6):
Ethernet (RMII + LAN8720A) → lwIP → MQTT → Mosquitto → Home Assistant. Pokretanje cijelog sistema
je u [`docs/run-system.md`](../docs/run-system.md).

- Firmver je zajednicki za sve podsisteme: [`../firmware/`](../firmware/) (`komfor.ioc` je izvor istine za pinove i takt)
- Kod komfora: [`../firmware/App/comfort/`](../firmware/App/comfort/); struktura i novi moduli: [`docs/architecture.md`](../docs/architecture.md)
- MQTT namespace: `komfor/`, `uniq_id` prefiks: `komfor_`
- Pinovi i periferije: [`docs/pinout.md`](../docs/pinout.md)
- Build: `make -C firmware -j4`
- Flash: `openocd -f interface/cmsis-dap.cfg -c "transport select swd" -f target/stm32f4x.cfg -c "program firmware/build/komfor.elf verify reset exit"`

## Hardver i ožičenje

Moduli su click-ovi u mikroBUS socketima kartice (pinovi po socketu su u šemi SiBRAIN-a):

| Socket | Šta je u njemu | Veza sa MCU-om | Status |
|---|---|---|---|
| 1 | DALI 2 click | TX na PE11 (RST), RX na PD3 (INT) | predajnik radi; potrebni napajanje DALI sabirnice i lampa (#16) |
| 2 | Zigbee modul 1 (Ebyte E18-MS1PA2-IPX, adapter) | USART2: PD6 RX, PD5 TX | UART veza radi, mreža formirana (router, vidi *Zigbee* niže) (#17) |
| 4 | Zigbee modul 2 (isti tip) | USART6: PC7 RX, PC6 TX | koordinator mreže |
| 3, 5 | zauzima energija: Motion click (socket 3), Relay 3 click (socket 5), vidi #55 | PD2/PB4 (socket 3), PE15/PD7 (socket 5) | pinovi u `.ioc` (#68) |
| van soketa | Ventilator (PC ventilator 12 V, 4-žični: crvena +, crna GND, plava PWM, žuta tahometar) | PWM (plava) na PD12, zasebno napajanje 12 V, zajednička masa (#13) | testirano na ploči: brzina 2–100 %, na 0 % staje |
| van soketa | Temp&Hum 17 (HS3001), Ambient 11 (VEML6035) | I2C1 žicama: PB8 SCL, PB9 SDA, 3V3, GND (adrese `0x44` i `0x29`) | planirano; provjeri `komfor/i2c_scan` poslije spajanja |

I2C ima dvije magistrale: I2C1 (PB8 SCL, PB9 SDA, socketi 1-3) i I2C2 (PF1 SCL, PF0 SDA, socketi 4-5).
Firmver skenira obje, pa senzor može biti na bilo kojoj od njih (sada su senzori komfora žicama na I2C1, jer su socketi 3 i 5 zauzeti energijom). Brojevi socketa na štampanoj ploči se
nisu uvijek poklapali sa šemom; kad se promijeni raspored, provjeri `komfor/i2c_scan`.

## Softver (`firmware/App/comfort/`)

| Fajl | Šta radi |
|---|---|
| `comfort.c` | LED prekidač, uptime, temperatura čipa (ADC1), tasteri BTN1/BTN2, discovery tabela |
| `climate.c` | HS3001: temperatura i vlažnost sobe (mjerenje na 2 s) |
| `ambient.c` | VEML6035: osvijetljenost |
| `fan.c` | PWM ventilatora: TIM4 CH1 na PD12, 25 kHz (`common/lib/pwm_util` računa duty) |
| `dali.c` | DALI okvir i predajnik (TIM6, 2400 Hz); logika okvira je u `common/lib/dali_frame` |
| `zigbee.c` | UART most za dva Zigbee modula (USART2, USART6) i slanje/prijem poruka preko Ebyte okvira; logika okvira je u `common/lib/zb_frame` |
| `../core/phy_recover.c` | oporavak PHY-a poslije reseta MCU-a |

## MQTT topici

| Topic | Smjer | Sadržaj |
|---|---|---|
| `komfor/led/set`, `komfor/led/state` | HA ↔ ploča | LED PE0 (`ON`/`OFF`) |
| `komfor/uptime`, `komfor/temperature`, `komfor/vref_mv` | ploča → HA | uptime (s), temperatura čipa (°C), VREF+ (mV) |
| `komfor/button1`, `komfor/button2` | ploča → HA | `ON` kad je pritisnut |
| `komfor/room_temp`, `komfor/room_humidity`, `komfor/room_lux` | ploča → HA | °C, %, lx (ako je senzor spojen) |
| `komfor/i2c_scan` | ploča → HA | adrese nađene na I2C (npr. `i2c2:29,44`), `none` ako nema |
| `komfor/dali/set`, `komfor/dali/state`, `komfor/dali/bri/set` | HA ↔ ploča | DALI svjetlo: `ON`/`OFF`, svjetlina 0-100 |
| `komfor/fan/set`, `komfor/fan` | HA ↔ ploča | ventilator: `ON`/`OFF`, stanje |
| `komfor/fan/pct/set`, `komfor/fan/pct` | HA ↔ ploča | brzina ventilatora 0-100 % (0 = isključen) |
| `komfor/zigbee/zbN/rx` | ploča → HA | primljeni paket u obliku `48 65 6C | Hel` |
| `komfor/zigbee/zbN/tx`, `komfor/zigbee/zbN/txt` | HA → ploča | šalje se na UART kao heks bajtovi odnosno tekst (dijagnostika) |
| `komfor/zigbee/zbN/send` | HA → ploča | tekst (do 64 B) koji modul N šalje **drugom** modulu; ploča sama gradi Ebyte okvir |
| `komfor/zigbee/zbN/data` | ploča → HA | poruka koju je modul N primio od drugog modula (samo korisni podaci kao tekst; nestampani znakovi su `.`) |

## Zigbee

Moduli su Ebyte E18 (CC2530, Z-Stack 3.0.2) u **HEX načinu**: na UART govore okvire `55 LEN TIP KOD podaci XOR` (Ebyte „ZigBee 3.0 module HEX command standard specification“), a golog teksta ne razumiju. Zato `zbN/txt` sa običnim tekstom ne stiže drugom modulu; za to služi `zbN/send`.

**Uparivanje** (jednom, mreža ostaje spremljena u modulima i poslije gašenja napajanja):
1. drži NWK_KEY **≥ 5 s** na oba modula (izlazak iz mreže),
2. oba modula kratko pritisni (jedan postaje koordinator, drugi se pridruži).

**Provjera** (status svakog modula: `55 03 00 00 00`):
```
docker exec mosquitto mosquitto_pub -t 'komfor/zigbee/zb1/tx' -m '55 03 00 00 00'
```
U odgovoru `55 2A 00 00 <mreža> <tip> ...` mrežni status `00` je „u mreži“, a tip `00` koordinator, `01` router. Provjereno na pločama: zb2 je koordinator (kratka adresa `0000`), zb1 router (`475E`), kanal 11, isti PANID.

**Prijenos poruke:**
```
docker exec mosquitto mosquitto_sub -t 'komfor/zigbee/#' -v     # terminal 1
docker exec mosquitto mosquitto_pub -t 'komfor/zigbee/zb1/send' -m 'zdravo'   # terminal 2
```
Poruka stiže na `komfor/zigbee/zb2/data` kao `zdravo`, a obrnuto sa `zb2/send` na `zb1/data`. U Home Assistantu isto radi kartica *Zigbee* na stranici *Komfor* (polja „Modul N šalje“ i „Modul N primio“). Na `rx` se uz to vide sirovi okviri (potvrda slanja `8F 02`, odgovor `82 0B`, redovni izvještaj `82 0A`).

## Poznata ograničenja

- **CCS811 (Air quality 3 click)** nije detektovan ni u jednom socketu, vjerovatno je neispravan (#41).
- **DALI** je provjeren osciloskopom na pinu PE11; reakcija lampe, polaritet i prijem odgovora nisu provjereni bez napajanja sabirnice (#16).
- **Zigbee:** `send` radi tek kad firmver zna kratku adresu drugog modula; upit statusa se šalje 3 s poslije paljenja i svakih 60 s, pa prva poruka može pasti ako se pošalje ranije. Moduli moraju biti u istoj mreži i HEX načinu (vidi *Zigbee*). Okvir veći od 64 B se ne šalje, a primljena poruka se objavljuje do 64 B. Ostatak (aktivni izvještaji, potvrde slanja) se i dalje vidi samo na `rx` kao sirovi paketi.
- Poslije paljenja ADC ponekad očita zasićenu vrijednost (`temperature 205.000`); pritisni RESET.
