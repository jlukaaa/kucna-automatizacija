# Plan ožičenja i dijeljenih podataka

Svaki podsistem napravi svoju maketu samostalno (svoja ploča, svoj `client_id`), a na kraju se sve
spaja u jedan sistem. Ovaj dokument određuje **ko objavljuje koji podatak** i **koliko žica i kablova
ide ka maketi**, da se pri spajanju ne sudare ni podaci ni pinovi. Pinovi se i dalje prvo upisuju u
[`pinout.md`](pinout.md), a MQTT pravila su u [`mqtt-contract.md`](mqtt-contract.md).

## Pravilo: jedan vlasnik, ostali čitaju preko MQTT-a

Svaka fizička veličina ima **jednog vlasnika** koji je mjeri i objavljuje u svom namespace-u.
Zajedničke uređaje (sobni senzori, rasvjeta, ventilator) drži **komfor**, jer ih koristi
najviše; energija i sigurnost koriste mjerenja. Drugi podsistemi veličinu samo **čitaju** (pretplata ili HA automatizacija, #22) i ne spajaju isti senzor
još jednom. Zbog toga radi isto kad su ploče odvojene i kad se spoje u jedan firmver: potrošač se
pretplati na topic vlasnika.

| Veličina / uređaj | Vlasnik | Topic | Ko koristi (predlog) |
|---|---|---|---|
| Temperatura sobe | komfor | `komfor/room_temp` | energija (grijanje) |
| Vlažnost sobe | komfor | `komfor/room_humidity` | |
| Osvijetljenost | komfor | `komfor/room_lux` | |
| Rasvjeta (DALI) | komfor | `komfor/dali/set`, `komfor/dali/state` | samo komfor; upravlja po alarmu i prisustvu, preko HA |
| Ventilator | komfor | `komfor/fan/set`, `komfor/fan/pct/set` | energija (po temperaturi) i sigurnost (po dimu), preko HA automatizacije |
| Prisustvo (PIR) | otvoreno (komfor ga ne koristi, vidi ispod) | do tada Motion click (#57) objavljuje `energija/soba/prisustvo/state`; poslije spajanja topic komfora, određuje se u #37 | energija, sigurnost |
| Grijač, struja | energija | `energija/...` | |
| Dim | sigurnost | topic određuje sigurnost | komfor (ventilator), preko HA |
| Alarm | sigurnost | `sigurnost/...` | komfor (rasvjeta) |

Dok su ploče odvojene, Motion click ima samo energija (#57) i komfor ga ne spaja. Komfor odustaje od
PIR-a (smatra da je neko kod kuće kad je sistem razoružan, [`rezimi-rada.md`](rezimi-rada.md)), pa
vlasnika PIR-a poslije spajanja treba dogovoriti između energije i sigurnosti (#37). Komfor ne radi ni
senzor kvaliteta zraka (CCS811, #41 zatvoren): dim ostaje kod sigurnosti. Ventilator drugi podsistemi ne upravljaju direktno iz firmvera, nego preko HA
automatizacija (#22) koje šalju na topice komfora.

Otvoreno: da li se mjeri jedna temperatura za sobu (komfor), pa je energija koristi umjesto
vlastitog Temp&Hum clicka (#58, isti HS3001 na 0x44).

## Komfor: signali i žice

Senzori ne moraju biti u mikroBUS socketu. Idu žicama ka maketi, a na ploči na pin header.

| Signal | Od | Do | Žice | Kabl | Pin na ploči |
|---|---|---|---|---|---|
| I2C1: HS3001 (0x44), VEML6035 (0x29) | ploča | senzori u maketi | 6: SDA, SCL, 3V3, GND×3 | **Cat6 #1**, SDA i SCL svaki upareni s GND | I2C1: PB9 SDA, PB8 SCL (natpisi na MCU kartici SiBRAIN), 3V3 i GND s kartice ili s bilo kojeg 3V3/GND pina ploče |
| DALI sabirnica | DALI 2 click (socket 1) | DALI click na čvoru 3 (mini PCB, PIC + PWM za LED/traku), a kasnije lampa / driver | 2: DA+, DA- (bez polariteta) | zaseban kabl | u socketu (PE11 TX, PD3 RX); napajanje sabirnice posebno (#16), vidi `dali-prijemnik.md` |
| RS-485 (A, B, GND) | RS485 2 click (MAX3471, 3,3 V) u socketu 2 kad Zigbee ruter pređe na mini PCB | čvor na mini PCB-u (MCU + SN65HVD72, Motion click u mikroBUS slotu) | 3 | **Cat6 #2**, A/B jedna parica | USART2 (PD5/PD6); DE na CS i RE na PWM pin socketa 2, pinove provjeriti u šemi ploče i upisati u `pinout.md` (#15) |
| Zigbee | koordinator u socketu 4; ruter u socketu 2 dok čvor 1 nije gotov | bežično | 0 | antene IPEX van kućišta | USART6 (PC6/PC7); USART2 (PD5/PD6) dok je ruter u socketu 2 |
| Ventilator (PWM) | ploča | PC ventilator 12 V, 4 žice (crvena +, crna GND, plava PWM, žuta tahometar) | 2 u Cat6: PWM (plava ventilatora) i GND, iz iste parice | **Cat6 #1**, preostala parica; 12 V adapter spojen na ventilator, ne kroz Cat6; GND adaptera, crna žica ventilatora i GND iz Cat6 na jednoj tački | PD12 (TIM4 CH1), GND ploče |

Veze komfora: Ethernet između ploče i laptopa (MQTT), I2C senzori na Cat6 kablu, **RS-485** do
žičnog čvora i **Zigbee** do bežičnog čvora. Oba čvora su mini PCB-ovi (MCU + transiver, odnosno MCU +
Zigbee modul + senzori), prema dogovoru s profesorom; zbog kratkih rokova se rade prije maketa.

Pravila za kablove:

- **I2C je kratak**: do oko 1 m pri 100 kHz; napon samo 3,3 V; click-ovi već imaju pull-up otpornike
  (ne dodavati nove ako ukupno spada ispod ~2 kΩ).
- **Mrežni napon (230 V) nikad ne ide u Cat6** ni uz niskonaponske kablove; releji i lampe imaju
  odvojene, označene vodove.
- **Ne koristiti RJ45 priključak za senzore**, da se ne utakne u switch.
- Jedan Cat6 ima 8 žila: I2C zauzima šest, a preostala parica nosi PWM ventilatora i GND. Ako se na senzorima pojave greške (`i2c_scan none`, skokovi očitanja), PWM voditi odvojenim kablom.
- **12 V napajanje ventilatora ne ide kroz Cat6**; adapter se spaja direktno na ventilator, a masa je zajednička s pločom preko GND žice iz Cat6. Tahometar (žuta) se ne koristi.

## Resursi ploče (za spajanje u jednu ploču)

| Resurs | Stanje | Rizik |
|---|---|---|
| mikroBUS socketi | 5: DALI (1), Zigbee (2, 4), Motion (3), Relay 3 (5) | **svi zauzeti**; socket 2 se oslobađa kad Zigbee ruter pređe na mini PCB (tu ide RS-485 click); sigurnost traži još, pa ostalo žicama preko headera |
| I2C adrese | 0x44 (HS3001), 0x29 (VEML6035) | isti HS3001 u #58: jedan senzor, ili energija na I2C2 (PF0 SDA, PF1 SCL), gdje nema sudara s komforom na I2C1 |
| USART | USART2 (socket 2) i USART6 (socket 4) zauzeti; USART1 i USART3 slobodni | USART2 prelazi na RS-485 click kad ruter ode sa socketa 2 (#15) |
| Zigbee mreža | komfor i energija (#60) imaju svoje module | različit PAN ID i kanal da se ne miješaju |
| IP, MAC, `client_id` | plan u `mqtt-contract.md` | već dodijeljeno (.2, .3, .4) |

## Sigurnost i energija: dopuniti

Isti format kao tabela komfora (signal, od, do, broj žica, kabl, pin). Prvo upisati pinove u
[`pinout.md`](pinout.md), pa tek onda ovdje.

| Signal | Od | Do | Žice | Kabl | Pin na ploči |
|---|---|---|---|---|---|
| (energija) Relay 3 click | socket 5 | grijač | | | PE15, PD7 |
| (energija) Motion click | socket 3 | | | | PD2, PB4 |
| (energija) AMR Current click | | | | | |
| (sigurnost) | | | | | |
