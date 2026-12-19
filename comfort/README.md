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
| 2 | Zigbee modul 1 (Ebyte E18-MS1PA2-IPX, adapter) | USART2: PD6 RX, PD5 TX | UART veza radi, bežični dio nije podešen (#17) |
| 4 | Zigbee modul 2 (isti tip) | USART6: PC7 RX, PC6 TX | kao gore |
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
| `zigbee.c` | UART most za dva Zigbee modula (USART2, USART6) |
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
| `komfor/zigbee/zbN/tx`, `komfor/zigbee/zbN/txt` | HA → ploča | šalje se na UART kao heks bajtovi odnosno tekst |

## Poznata ograničenja

- **CCS811 (Air quality 3 click)** nije detektovan ni u jednom socketu, vjerovatno je neispravan (#41).
- **DALI** je provjeren osciloskopom na pinu PE11; reakcija lampe, polaritet i prijem odgovora nisu provjereni bez napajanja sabirnice (#16).
- **Zigbee:** moduli odgovaraju `OK` na UART, ali između sebe ne razmjenjuju poruke dok se ne podese uloge i režim; za to treba Ebyte specifikacija komandi (#17).
- Poslije paljenja ADC ponekad očita zasićenu vrijednost (`temperature 205.000`); pritisni RESET.
