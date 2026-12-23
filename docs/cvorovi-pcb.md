# Mini PCB čvorovi: Zigbee i RS-485

Profesor traži dvije male ploče, jednu koja glumi **bežični** senzor (Zigbee), drugu **žični** (RS-485).
Obje imaju isti princip: MCU + komunikacioni modul + senzori. Do oko **18. 1.** ploče treba nacrtati u
KiCadu i profesoru poslati **Gerber fajlove i BOM**, jer se naručuju uz narudžbu za RE. Ovo je prijedlog
koji se potvrđuje prije crtanja šeme.

```mermaid
flowchart LR
  subgraph G["Gateway: STM32 ploča (Ethernet, MQTT)"]
    ZC["E18 koordinator (zb2, socket 4)"]
    RS["RS485 2 click u socketu 2 (USART2)"]
  end
  subgraph N1["Čvor 1: Zigbee"]
    M1["PIC24FJ64GA702"] --- ZR["E18 ruter"]
    M1 --- S1["mikroBUS slot: Temp&Hum 17 click (HS3001)"]
  end
  subgraph N2["Čvor 2: RS-485"]
    M2["PIC24FJ64GA702"] --- T2["SN65HVD72"]
    M2 --- S2["mikroBUS slot: Motion click (PIR)"]
  end
  ZC -. "Zigbee 2,4 GHz" .- ZR
  RS == "A, B, GND (Cat6)" === T2
```

## MCU: PIC24FJ64GA702

28 pina (SOIC, SSOP, QFN, UQFN), 2,0 do 3,6 V, 2 UART-a, 2 I2C, 10 kanala 12-bitnog ADC-a, PPS, do 32 MHz.
Za ručno lemljenje: **SOIC-28 (`-I/SO`)**. Pinovi ispod su iz tabele 3 (28-pin SOIC, SSOP, SPDIP)
datasheeta PIC24FJ256GA705 porodice (DS30010118); GA702 varijante dijele isti raspored.

Zajedničko za oba čvora:

| Pin | Funkcija | Napomena |
|---|---|---|
| 1 | MCLR | pull-up 10 kΩ na 3V3, na ICSP |
| 4, 5 | PGD1 (RB0), PGC1 (RB1) | ICSP; ostaviti slobodne |
| 13, 28 | VDD, AVDD/VDD | 100 nF uz svaki pin |
| 8, 19, 27 | VSS | masa |
| 20 | VCAP | **10 µF keramika na masu**, nikako na VDD, trag do 6 mm |
| 2, 3 | RA0 (RP26), RA1 (RP27) | debug UART2: TX, RX (zaglavlje 3 pina) |

U konfiguraciji isključiti JTAG (TCK i TDO dijele pinove 17 i 18 sa I2C1).

## Zajednički slot za senzor (mikroBUS)

Oba čvora imaju isti **mikroBUS slot** (dva ženska zaglavlja 1×8, razmak 2,54 mm) u koji ide gotov click.
Ploča "glumi senzor": MCU i komunikacija su na ploči, a sam senzor je click koji već imamo. Razmak između
redova provjeri u mikroBUS specifikaciji i izmjeri na svojoj ploči ili adapteru. Raspored pinova utičnice:
lijevo odozgo AN, RST, CS, SCK, MISO, MOSI, +3,3 V, GND, a desno u istim redovima PWM, INT, RX, TX, SCL,
SDA, +5 V, GND (red po red: AN-PWM, RST-INT, CS-RX, SCK-TX, MISO-SCL, MOSI-SDA, +3,3 V-+5 V, GND-GND).

| mikroBUS | MCU pin | Napomena |
|---|---|---|
| SDA, SCL | 18 (RB9, SDA1), 17 (RB8, SCL1) | pull-up 4,7 kΩ na 3V3, lemiti samo ako ih click nema |
| INT | 25 (RB14) | digitalni ulaz (promjena stanja) |
| RST | 26 (RB15) | izlaz |
| AN | 23 (RB12, AN8) | analogni ulaz |
| PWM | 24 (RB13, OCM1D) | izlaz MCCP1 |
| +3,3 V, +5 V, GND | napajanje | 5 V samo ako ga ploča ima |
| CS | 6 (RB2) | izlaz; rezerva za click kome je EN na CS (Motion click, vidi dolje) |
| SCK, MISO, MOSI, TX, RX | ne spajaju se | slobodno |

Napajanje clickova: Temp&Hum 17 radi na 3,3 ili 5 V (bira se jumperom VCC SEL na clicku), a Motion samo na
3,3 V. MCU je na 3,3 V, pa oba clicka napajati sa 3,3 V, a VCC SEL na Temp&Hum 17 postaviti na 3,3 V.

## Čvor 1: Zigbee (MCU + E18 + Temp&Hum 17 click)

| Pin | Funkcija | Spaja se na |
|---|---|---|
| 16 | RB7 (RP7), U1TX | E18 pin 10 (P1.5) |
| 15 | RB6 (RP6), U1RX | E18 pin 11 (P1.4) |
| 21 | RB10 (RP10), izlaz | E18 pin 24 (RESET) |
| 22 | RB11 (RP11), otvoreni kolektor | E18 pin 6 (NWK_KEY), uz taster na masu |
| 17, 18, 23 do 26 | mikroBUS slot | vidi tabelu iznad |

E18 pinovi 12 i 13 (RUN_LED, NWK_LED) idu na LED-ove sa otpornikom prema 3V3 (aktivni nisko). Priručnik
označava smjer UART pinova nedosljedno, pa **prije crtanja provjeri multimetrom na postojećem adapteru**
koji E18 pin prima TX, a koji daje RX. Pinovi 3 i 4 (DC, DD) su za CC Debugger; opcioni 5-pinski header (GND, 3V3, DC, DD, RESET), ne mora se lemiti.

Click Temp&Hum 17 nosi HS3001 (I2C adresa 0x44), pa nema potrebe za lemljenjem 6-LGA kućišta.

## Čvor 2: RS-485 (MCU + transiver + Motion click)

Transiver: **SN65HVD72** (SOIC-8), 3,3 V, half-duplex, do 250 kbps. Pinovi: 1 R, 2 RE, 3 DE, 4 D, 5 GND,
6 A, 7 B, 8 VCC.

| Pin | Funkcija | Spaja se na |
|---|---|---|
| 16 | RB7 (RP7), U1TX | SN65HVD72 pin 4 (D) |
| 15 | RB6 (RP6), U1RX | SN65HVD72 pin 1 (R) |
| 11 | RB4 (RP4), izlaz | SN65HVD72 pinovi 2 i 3 (RE i DE spojeni) |
| 21 | RB10, izlaz | statusna LED |
| 17, 18, 23 do 26 | mikroBUS slot | vidi tabelu iznad; Motion click: izlaz na INT, uključivanje (EN) na RST |

Motion click (MIKROE-1589: PIR500B + BISS0001) radi samo na 3,3 V, izlaz pokreta ide na INT, a RST uključuje
i isključuje senzor. Dokumentacija na jednom mjestu navodi CS umjesto RST za EN, pa su na ploči spojeni i RST (RB15) i CS (RB2); provjeri šemu svog clicka i u firmveru koristi pravi pin.
Ima i fotootpornik za noćni režim (jumper), pa poseban LDR na ploči nije potreban.

A i B idu na vijčanu stezaljku (A, B, +5 V, GND), bez RJ45 priključka (da se ne utakne u switch).
Zatvarač 120 Ω između A i B preko jumpera (samo na krajevima sabirnice).

Napajanje: 5 V i masa mogu ići istim Cat6 kablom (preostale parice), a na ploči LDO na 3,3 V.

## Gateway strana

Druga strana veze je STM32 ploča komfora; kad se podsistemi spoje, to je jedna zajednička ploča.

- **Zigbee:** koordinator je postojeći E18 (zb2, socket 4). Čvor 1 koristi drugi E18 modul kao ruter, pa
  uparivanje radi isto kao danas (dugi pa kratki pritisak NWK_KEY).
- **RS-485:** RS485 2 click (MIKROE-2700, MAX3471, 3,3 V) u mikroBUS socketu 2, USART2 (PD5/PD6). Socket 2
  se oslobađa kad Zigbee ruter (zb1) pređe na čvor 1. DE ide na CS, a RE na PWM pin socketa; te pinove
  provjeriti u šemi ploče i upisati u `pinout.md` i `.ioc`. Na kraju sabirnice treba terminator 120 Ω.

## Lista dijelova (po jednom čvoru)

| Dio | Čvor 1 | Čvor 2 | Napomena |
|---|---|---|---|
| PIC24FJ64GA702-I/SO | 1 | 1 | SOIC-28, ručno lemljenje |
| Keramički kondenzator 10 µF (VCAP, ulaz i izlaz LDO) | 3 | 3 | ≥ 16 V, ESR < 5 Ω |
| Keramički kondenzator 100 nF | 4 | 4 | uz VDD i LDO |
| Otpornik 10 kΩ (MCLR) | 1 | 1 | |
| LDO 3,3 V, ≥ 600 mA (npr. AP2112K-3.3) | 1 | 1 | E18-MS1PA1 vuče oko 140 mA pri 20 dBm; za PA2 provjeriti u priručniku |
| ICSP zaglavlje 1×5 | 1 | 1 | MCLR, 3V3, GND, PGD, PGC |
| Zaglavlje debug UART 1×3 | 1 | 1 | TX, RX, GND (RA0 i RA1) |
| mikroBUS utičnica (2 × ženska zaglavlja 1×8) | 1 | 1 | slot za click |
| Otpornici 4,7 kΩ (I2C pull-up) | 2 | 2 | opciono, samo ako click nema svoje |
| E18-MS1PA2-IPX + IPEX antena | 1 | 0 | imamo dva, jedan je koordinator |
| Taster (NWK_KEY) i LED-ovi sa otpornicima | 1 / 3 | 0 / 1 | |
| SN65HVD72D (SOIC-8) | 0 | 1 | |
| Otpornik 120 Ω + jumper | 0 | 1 | zatvarač sabirnice |
| Vijčana stezaljka 4 pina | 0 | 1 | A, B, +5 V, GND |
| Zaglavlje napajanja 5 V | 1 | 0 | |
| Otpornik 100 kΩ (pull-down DE/RE) | 0 | 1 | da sabirnica bude u prijemu dok MCU ne postavi pin |
| Zaglavlje CC Debugger 1×5 | 1 | 0 | opciono, ne mora se lemiti |

Clickovi koji ulaze u slot (nisu dio PCB-a): Temp&Hum 17 click (MIKROE-4702, već imamo) i Motion click
(MIKROE-1589; Anđela ga ima na svojoj ploči, za čvor 2 treba još jedan ili njen).
Na gateway strani još: RS485 2 click (MIKROE-2700) i Cat6 kabl.

## Rokovi (prijedlog)

| Do | Šta |
|---|---|
| 28. 12. | potvrđeni pinovi i BOM; KiCad projekat sa footprintima (E18, SOIC-28, SOIC-8, mikroBUS) |
| 4. 1. | šeme oba čvora, ERC bez grešaka |
| 11. 1. | raspored obje ploče, DRC bez grešaka |
| 14. 1. | pregled šema i rasporeda (kolege, profesor ako stigne) |
| 15. 1. | Gerber fajlovi i BOM poslani profesoru |
| 18. 1. | rezerva |

## Footprinti koji su potrebni u KiCadu

PIC24FJ64GA702 u SOIC-28 (širina 7,5 mm), SN65HVD72 u SOIC-8, E18-MS1PA2-IPX (24 pina, razmak
1,27 mm, crtež je u priručniku; vjerovatno nema u standardnoj biblioteci), zaglavlja 2,54 mm (ICSP,
debug UART, mikroBUS slot), vijčana stezaljka 5,08 mm, otpornici i kondenzatori u 0603 ili 0805,
LED-ovi i tasteri. Svaki dio u BOM-u treba imati tačan broj dijela proizvođača i dobavljača.

## Otvorena pitanja

1. Čvor 1: ostaje li ventilator na PWM pinu slota (RB13) ili se ne koristi.
2. Napajanje čvorova: 5 V adapter ili kroz Cat6 (čvor 2).
3. Alat za firmver (MPLAB X sa XC16 ili mikroC) i ko ga piše.
4. Motion click za čvor 2: nabaviti još jedan ili posuditi od energije.
5. Protokol RS-485 okvira (adresa, tip, podaci, CRC); radi se paralelno sa pločom.
