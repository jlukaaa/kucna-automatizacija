# Mini PCB čvorovi: Zigbee, RS-485 i DALI

Profesor traži dvije male ploče, jednu koja glumi **bežični** senzor (Zigbee), drugu **žični** (RS-485).
Obje imaju isti princip: MCU + komunikacioni modul + senzori. Ploče su nacrtane u KiCadu (v1.1, ERC i DRC
bez grešaka); profesoru se do **15. 1.** (rezerva 18. 1.) šalju **Gerber fajlovi i BOM**, a naručuje ih on
uz narudžbu za RE (može zamijeniti dio koji nije dostupan). Ploče još nisu proizvedene ni testirane.

**Promjena od 29. 12. (poslije sastanka):** profesor je odlučio da RS-485 komunikacija ne ide u sistem, a na ploči
sa PIC-om se pravi **DALI prijemnik**: DALI click u mikroBUS slotu prima okvire koje šalje gateway (STM32, već radi
`dali.c`), PIC ih dekodira i PWM-om upravlja LED diodom ili trakom preko jačeg tranzistora. Ploče Zigbee i RS-485
(v1.1) ostaju **nepromijenjene** u paketu za profesora, a za DALI se crta **treća ploča** (čvor 3, `cvor-dali`): kopija
`cvor-rs485` bez transivera i sa MOSFET-om. Detalji rada: [`dali-prijemnik.md`](dali-prijemnik.md).

| | Čvor 1: Zigbee | Čvor 2: RS-485 | Čvor 3: DALI prijemnik |
|---|---|---|---|
| KiCad projekat | [`cvor-zigbee`](../comfort/hardware/cvor-zigbee/) | [`cvor-rs485`](../comfort/hardware/cvor-rs485/) | `cvor-dali` (tek se crta) |
| Dokumentacija (PDF, pinovi i komponente) | `cvor-zigbee-dokumentacija.pdf` | `cvor-rs485-dokumentacija.pdf` | poslije crtanja |
| Gerber paket | `cvor-zigbee-gerber-v1.1.zip` | `cvor-rs485-gerber-v1.1.zip` | poslije crtanja |
| BOM (Mouser) | `cvor-zigbee/bom/` | `cvor-rs485/bom/` | poslije crtanja |
| Popis veza (netlista) | [`cvorovi-netlist.md`](cvorovi-netlist.md) | [`cvorovi-netlist.md`](cvorovi-netlist.md) | poslije crtanja |
| Dimenzije | 40 × 68 mm | 40 × 60 mm | oko 40 × 60 mm |

Zajednički BOM za obje ploče je u [`comfort/hardware/bom/`](../comfort/hardware/bom/).

```mermaid
flowchart LR
  subgraph G["Gateway: STM32 ploča (Ethernet, MQTT)"]
    ZC["E18 koordinator (zb2, socket 4)"]
    RS["RS485 2 click u socketu 2 (USART2)"]
    DL["DALI 2 click u socketu 1 (PE11 TX, PD3 RX)"]
  end
  subgraph N1["Čvor 1: Zigbee"]
    M1["PIC24FJ64GA702"] --- ZR["E18 adapter (mikroBUS slot, donja strana)"]
    M1 --- S1["mikroBUS slot: Temp&Hum 17 click (HS3001)"]
  end
  subgraph N2["Čvor 2: RS-485"]
    M2["PIC24FJ64GA702"] --- T2["SN65HVD72"]
    M2 --- S2["mikroBUS slot: Motion click (PIR)"]
  end
  subgraph N3["Čvor 3: DALI prijemnik"]
    M3["PIC24FJ64GA702"] --- S3["mikroBUS slot: DALI click (INT = RX)"]
    M3 -- "PWM (RB4)" --> Q3["Q1 MOSFET -> LED / traka"]
  end
  ZC -. "Zigbee 2,4 GHz" .- ZR
  RS == "A, B, GND (Cat6)" === T2
  DL == "DALI sabirnica + napajanje sabirnice" === S3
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
Ploča "glumi senzor": MCU i komunikacija su na ploči, a sam senzor je click koji već imamo. Razmak između redova je 22,86 mm (kao na click boardu). Raspored pinova utičnice:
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

## Čvor 1: Zigbee (MCU + E18 adapter + Temp&Hum 17 click)

Ploča ima **dva mikroBUS slota**. Na gornjoj strani je slot za senzor (Temp&Hum 17 click), a na donjoj
strani slot za **E18 adapter** koji već imamo (isti kao u socketima 2 i 4 na STM32 ploči), pa E18 modul nije
dio PCB-a. Adapter se utiče odozdo, a njegov široki dio (oko 46 mm) ostaje ispod ploče; ploču treba
podići distancerima oko 12 mm ili više.

Adapter koristi samo UART i napajanje (taster NWK_KEY i LED-ovi su na adapteru). Pinovi PIC-a:

| Pin | Funkcija | Spaja se na |
|---|---|---|
| 16 | RB7 (RP7), U1TX | J6.4 (TX), adapter dobija podatke |
| 15 | RB6 (RP6), U1RX | J6.3 (RX), adapter šalje podatke |
| 17, 18, 23 do 26, 6 | mikroBUS slot za senzor | vidi tabelu iznad |

Napajanje adaptera: J5.7 (3V3), J6.7 (5V) i GND (J5.8, J6.8); oba napona su dostupna, a adapter uzima onaj
koji koristi. E18 modul vuče do oko 168 mA pri slanju, što AP2112K (600 mA) podnosi. UART pinovi su
remapabilni (PPS), pa se TX i RX mogu zamijeniti u firmveru bez izmjene ploče. Uparivanje je kao na STM32
ploči (vidi `comfort/README.md`, odjeljak Zigbee).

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

A i B idu na vijčanu stezaljku (A, B, +5 V, GND; Phoenix MPT 0,5/4-2,54, razmak 2,54 mm), bez RJ45 priključka (da se ne utakne u switch).
Zatvarač 120 Ω između A i B preko jumpera (samo na krajevima sabirnice).

Napajanje: 5 V i masa mogu ići istim Cat6 kablom (preostale parice), a na ploči LDO na 3,3 V.

## Čvor 3: DALI prijemnik (MCU + DALI click + MOSFET)

Čvor prima DALI okvire sa gatewaya, a PIC iz njih računa nivo svjetla i PWM-om upravlja LED diodom ili trakom.
Odgovori (backward frame) se ne šalju, samo prijem. Logika (dekoder okvira, adresiranje, nivo u PWM) je u
`common/lib/dali_rx` i `common/lib/dali_ctrl`, vidi [`dali-prijemnik.md`](dali-prijemnik.md).

**Kako nastaje ploča:** u KiCadu kopirati projekat `cvor-rs485` (Save As u novu mapu `cvor-dali`, uz `fp-lib-table`), pa
obrisati RS-485 dio i dodati stepen snage. Sve ostalo (PIC, LDO, ICSP, debug UART, mikroBUS slot, statusna LED,
stezaljka) ostaje kao na v1.1, pa su ERC i DRC samo ponovna provjera.

DALI click ide u mikroBUS slot. **DALI 2 click** (MIKROE-2672) šalje na RST (TX) i prima na INT (RX), a PWM i
ostali pinovi su mu nespojeni; prima 3,3 V ili 5 V (jumper JP2 na 3,3 V). Pinovi PIC-a:

| Pin | Funkcija | Spaja se na |
|---|---|---|
| 25 | RB14, ulaz (promjena stanja) | mikroBUS INT = DALI RX |
| 26 | RB15, izlaz | mikroBUS RST = DALI TX; ostaje u mirovanju (sabirnica slobodna), ne šalje se |
| 11 | RB4 (RP4), izlaz | PWM preko PPS (izlaz MCCP) na R2, pa na gejt Q1; mreža `RS_DIR` se preimenuje u `LED_PWM`. mikroBUS PWM (RB13) ostaje slobodan |
| 21 | RB10, izlaz | statusna LED |
| 17, 18, 23, 6 | mikroBUS | I2C, AN i CS ostaju slobodni |

Stariji **DALI click** (MIKROE-1297) može RX dovesti i na PWM pad (jumper J1: INT ili PWM); jer gejt nije na RB13, ploča radi i sa J1 u bilo kojem položaju, a u zadanom je INT.

### Razlike u odnosu na `cvor-rs485`

| Šta | Kako |
|---|---|
| **Q1** N-MOSFET, logic-level (otvara se na 3,3 V), SOT-23 | npr. **IRLML6344TRPBF** (30 V, 5 A, Rds(on) oko 30 mΩ pri 2,5 do 4,5 V). Za traku do oko 2 A (24 W na 12 V); za više treba DPAK/TO-252 i provjera Rds(on) pri 3,3 V. Provjeriti datasheet i stanje na Mouseru |
| Gejt | od RB4 (pin 11, mreža `RS_DIR` preimenovana u `LED_PWM`) preko **R2 220 Ω** na gejt; **R3 10 kΩ** gejt–GND da LED ostane ugašena dok PIC ne postavi pin (isto kao na STM32 strani, `docs/traka.md`) |
| Izvor | na GND; drejn na stezaljku |
| Stezaljka J5 | pin 1 (A) ostaje slobodan, **pin 2 (B) postaje LED−** (drejn Q1), pin 3 +5 V, pin 4 GND. Plus trake ide direktno na napajanje trake (npr. 12 V adapter), a **minus tog adaptera mora biti spojen na GND ploče (J5.4)** |
| Trag drejna | najmanje 1 mm (do 2 A); provjeriti nazivnu struju stezaljke MPT 0,5/4-2,54 |
| Briše se | U2 (SN65HVD72), stari R2 (100 kΩ) i R3 (120 Ω), JP1 i sve veze RS_A, RS_B, RS_D, RS_R (novi otpornici pri anotaciji dobiju oznake R2 i R3); **C6 ostaje** (kroz njegov vod ide +3V3 do pina 13 PIC-a). RB6 i RB7 ostaju slobodni (NC) |
| Ne treba | zaštitna dioda: LED traka nije induktivno opterećenje. Osigurač (2 do 3 A) ide na napajanje trake, ne na ploču |

Pin RB4 (RP4) je izabran jer je vod `RS_DIR` od njega već nacrtan do donje strane ploče, a ne dijeli se sa
mikroBUS slotom. PWM izlaz (SCCP/MCCP compare) se na RB4 mapira preko PPS-a (RP4); to je jedino što se radi u
firmveru, ploča ostaje ista. Ako se pokaže da izlaz ne ide na RB4, rezerva je RB13 (OCM1D) bez PPS-a, ali tada gejt
dijeli vod sa mikroBUS PWM padom.

## Gateway strana

Druga strana veze je STM32 ploča komfora; kad se podsistemi spoje, to je jedna zajednička ploča.

- **Zigbee:** koordinator je postojeći E18 (zb2, socket 4). Čvor 1 koristi drugi E18 (u adapteru) kao ruter, pa
  uparivanje radi isto kao danas (dugi pa kratki pritisak NWK_KEY).
- **DALI:** DALI 2 click u mikroBUS socketu 1 (PE11 TX, PD3 RX), `dali.c`; od njega dvije žice (bez polariteta) idu do
  DALI clicka na čvoru 3, uz napajanje sabirnice. Nema promjena na STM32 strani.
- **RS-485** (ploča ostaje, ali profesor ne traži komunikaciju u sistemu): RS485 2 click (MIKROE-2700, MAX3471, 3,3 V) u mikroBUS socketu 2, USART2 (PD5/PD6). Socket 2
  se oslobađa kad Zigbee ruter (zb1) pređe na čvor 1. DE ide na CS, a RE na PWM pin socketa; te pinove
  provjeriti u šemi ploče i upisati u `pinout.md` i `.ioc`. Na kraju sabirnice treba terminator 120 Ω.

## Napajanje i LDO (provjera za v1.1)

Asistent je tražio provjeru da li LDO izdržava teret i dodatno blokiranje napajanja. Procjena za AP2112K-3.3
(600 mA, pad napona oko 0,25 V pri 600 mA, θJA 184 °C/W za SOT-25, termalni isklop 160 °C), prema datasheetima i
priručniku E18 modula, nije mjereno:

| Čvor | Najgori slučaj | Disipacija na LDO-u (5 V ulaz) | Prosjek |
|---|---|---|---|
| Zigbee | E18 slanje 168 mA + PIC oko 5 mA + LED oko 4 mA + senzor ≈ 180 mA | oko 0,31 W, porast oko 56 °C (Tj oko 81 °C pri 25 °C okoline) | oko 46 mA (prijem 36 mA), porast oko 14 °C |
| RS-485 | PIC oko 5 mA + transiver pri slanju oko 35 do 40 mA | ispod 0,1 W | znatno manje |
| DALI | PIC oko 5 mA + DALI click nekoliko mA (struja LED trake ne ide kroz LDO) | ispod 0,1 W | znatno manje |

Zaključak: LDO je dovoljan na obje ploče. Pretpostavka je da E18 adapter 3,3 V uzima sa pina 3V3 mikroBUS-a
(potvrđeno: adapter koristi i 3V3 i 5V sa utičnice). Zbog RF šuma i strujnih šiljaka u v1.1 je dodano po 100 nF
paralelno uz C1 (ulaz) i C2 (izlaz) LDO-a na obje ploče, a na Zigbee ploči i **C8 100 µF** (THT) na +3V3.
THT GND pinovi (letvice, stezaljka) ne trebaju vije jer već dodiruju GND ravan na donjem sloju; vije su potrebne
samo SMD GND padovima.

## Lista dijelova (po jednom čvoru)

Konačan popis sa Mouser brojevima je u BOM fajlovima i u PDF dokumentaciji svake ploče.

| Dio | Čvor 1 | Čvor 2 | Čvor 3 | Napomena |
|---|---|---|---|---|
| PIC24FJ64GA702-I/SO | 1 | 1 | 1 | SOIC-28, ručno lemljenje |
| AP2112K-3.3 (LDO 3,3 V, 600 mA) | 1 | 1 | 1 | E18 modul vuče do oko 168 mA pri slanju |
| Keramički kondenzator 10 µF, 0805 | 3 | 3 | 3 | VCAP, ulaz i izlaz LDO |
| Keramički kondenzator 100 nF, 0805 | 4 | 5 | 5 | uz VDD (C4, C5), transiver (čvor 2, C6; na čvoru 3 C6 ostaje) i 100 nF na ulazu i izlazu LDO-a (C6/C7 čvor 1, C7/C8 čvor 2) |
| Elektrolitski kondenzator 100 µF, THT Ø6,3 mm, razmak 2,5 mm (C8) | 1 | 0 | 0 | bulk na +3V3 uz LDO za strujne šiljke E18 modula, + pin na 3V3 |
| Otpornik 10 kΩ (MCLR) | 1 | 1 | 1 | |
| Otpornik 330 Ω i LED (status) | 1 / 1 | 1 / 1 | 1 / 1 | pin 21 |
| Otpornici 4,7 kΩ (I2C pull-up) | 2 | 2 | 2 | opciono (DNP), samo ako click nema svoje |
| ICSP zaglavlje 1×5 | 1 | 1 | 1 | MCLR, 3V3, GND, PGD, PGC |
| Zaglavlje debug UART 1×3 | 1 | 1 | 1 | TX, RX, GND (RA0 i RA1) |
| mikroBUS utičnica (2 × ženska zaglavlja 1×8) | 2 | 1 | 1 | čvor 1: senzor (gore) i adapter (dolje) |
| Vijčana stezaljka Phoenix MPT 0,5/4-2,54 | 1 | 1 | 1 | čvor 1: +5 V i GND; čvor 2: A, B, +5 V, GND; čvor 3: LED−, +5 V, GND |
| SN65HVD72 (SOIC-8) | 0 | 1 | 0 | nema na stanju na Mouseru, zamjena SN65HVD72D |
| Otpornik 120 Ω + jumper (JP1) | 0 | 1 | 0 | zatvarač sabirnice |
| Otpornik 100 kΩ (pull-down DE/RE) | 0 | 1 | 0 | da sabirnica bude u prijemu dok MCU ne postavi pin |
| N-MOSFET logic-level SOT-23 (Q1, npr. IRLML6344TRPBF) | 0 | 0 | 1 | stepen snage za LED/traku |
| Otpornici 220 Ω (R2) i 10 kΩ (R3) | 0 | 0 | 1 / 1 | gejt i pull-down gejta |

Clickovi i moduli koji ulaze u slotove (nisu dio PCB-a): Temp&Hum 17 click (MIKROE-4702, već imamo), E18
adapter (imamo dva, drugi je koordinator) i Motion click (MIKROE-1589; Anđela ga ima na svojoj ploči, za
čvor 2 treba još jedan ili njen). Čvor 3 koristi DALI click (dobijen). Na gateway strani još: RS485 2 click (MIKROE-2700) i Cat6 kabl za čvor 2; DALI 2 click je već u socketu 1.

## Rokovi

| Do | Šta | Stanje |
|---|---|---|
| 24. 12. | šeme i rasporedi obje ploče, ERC i DRC bez grešaka | gotovo |
| 24. 12. | Gerber paketi, BOM i PDF dokumentacija u repou | gotovo |
| 14. 1. | pregled šema i rasporeda (kolege, profesor ako stigne) | otvoreno |
| 15. 1. | Gerber fajlovi i BOM poslani profesoru | otvoreno |
| 18. 1. | rezerva | |
| 15. 1. | čvor 3 (DALI): šema i raspored u KiCadu, ERC i DRC, Gerber, BOM i PDF | otvoreno |

## Biblioteke i footprinti

PIC24FJ64GA702 u SOIC-28 (7,5 mm) nema u standardnoj biblioteci, pa je u repou:
`comfort/hardware/lib/Microcontroller-PIC24FJ64GA702-I_SO/` (simbol, footprint `PIC`, 3D model); oba projekta ga
koriste preko `fp-lib-table` sa relativnom putanjom. Ostalo je iz standardnih KiCad biblioteka: SOIC-8,
SOT-23-5, 0805, zaglavlja 2,54 mm, utičnice `PinSocket_1x08` i stezaljka `TerminalBlock_Phoenix_MPT-0,5-4-2.54`.
E18 modul nema footprint jer je na adapteru.

## Otvorena pitanja

1. Čvor 1: ostaje li ventilator na PWM pinu slota (RB13) ili se ne koristi.
2. Izvor 5 V za čvorove: obje ploče primaju 5 V na vijčanoj stezaljci; još se bira da li adapter ili, kod čvora 2, parice Cat6 kabla.
3. Alat za firmver (MPLAB X sa XC16 ili mikroC) i ko ga piše.
4. Motion click za čvor 2: nabaviti još jedan ili posuditi od energije.
5. ~~Protokol RS-485 okvira~~: dogovoren u [`rs485-protokol.md`](rs485-protokol.md) (adresa, naredba, podaci, CRC-16); ostaje master modul na STM32 i PIC firmver.
6. Čvor 3: nacrtati ploču (kopija `cvor-rs485` + Q1, R2, R3), potvrditi MOSFET i nazivnu struju stezaljke, dobiti napajanje DALI sabirnice (#16).
