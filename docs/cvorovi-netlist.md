# Mini PCB čvorovi: popis veza (netlista)

Popis veza **prema konačnim šemama** (v1.1) iz `comfort/hardware/cvor-rs485/` i `comfort/hardware/cvor-zigbee/`.
Oznake dijelova su iste kao u KiCadu i na pločama. Pinovi PIC24FJ64GA702 su za kućište SOIC-28. Plan i obrazloženje
pinova su u [`cvorovi-pcb.md`](cvorovi-pcb.md), a pregled po konektorima i komponentama u PDF dokumentaciji
svake ploče. Svi pinovi koji nisu navedeni su nespojeni (NC).

mikroBUS utičnice su dva zaglavlja 1×8 sa razmakom redova 22,86 mm: **lijevi red** (pinovi 1 do 8 = AN, RST, CS, SCK,
MISO, MOSI, +3,3 V, GND) i **desni red** (PWM, INT, RX, TX, SCL, SDA, +5 V, GND). Nazivi RX i TX su iz ugla ploče
(kao na STM32 socketima).

## Čvor 2: RS-485 (`cvor-rs485`)

Oznake: IC1 PIC24FJ64GA702-I/SO, U1 AP2112K-3.3 (SOT-23-5: 1 VIN, 2 GND, 3 EN, 4 NC, 5 VOUT), U2 SN65HVD72
(1 R, 2 RE, 3 DE, 4 D, 5 GND, 6 A, 7 B, 8 VCC), J1 ICSP 1×5 (1 MCLR, 2 3V3, 3 GND, 4 PGD, 5 PGC), J2 debug UART
1×3 (1 TX, 2 RX, 3 GND), J3 i J4 mikroBUS (lijevi i desni red), J5 stezaljka 4 pina (1 A, 2 B, 3 +5 V, 4 GND), JP1
jumper (terminator), R1 10 kΩ (MCLR), R2 100 kΩ (pull-down DE/RE), R3 120 Ω, R4 330 Ω, R5 i R6 4,7 kΩ (I2C, DNP),
C1 do C3 10 µF, C4 do C8 100 nF, D1 LED.

| Mreža | Pinovi |
|---|---|
| +5V | U1.1, U1.3, J4.7, J5.3, C1.1, C7.1 |
| +3V3 | IC1.13, IC1.28, U1.5, U2.8, J1.2, J3.7, R1.1, R5.2, R6.2, C2.1, C4.1, C5.1, C6.1, C8.1 |
| GND | IC1.8, IC1.19, IC1.27, U1.2, U2.5, J1.3, J2.3, J3.8, J4.8, J5.4, R2.2, C1.2, C2.2, C3.2, C4.2, C5.2, C6.2, C7.2, C8.2, D1.1 |
| MCLR | IC1.1, J1.1, R1.2 |
| ICSP_PGD | IC1.4, J1.4 |
| ICSP_PGC | IC1.5, J1.5 |
| DBG_TX | IC1.2, J2.1 |
| DBG_RX | IC1.3, J2.2 |
| VCAP | IC1.20, C3.1 |
| LED | IC1.21, R4.1 |
| LED_A (anoda D1 preko R4) | R4.2, D1.2 |
| MB_AN | IC1.23, J3.1 |
| MB_RST | IC1.26, J3.2 |
| MB_CS | IC1.6, J3.3 |
| MB_PWM | IC1.24, J4.1 |
| MB_INT | IC1.25, J4.2 |
| MB_SCL | IC1.17, J4.5, R5.1 |
| MB_SDA | IC1.18, J4.6, R6.1 |
| RS_A | U2.6, J5.1, R3.1 |
| RS_B | U2.7, J5.2, JP1.1 |
| RS_D | IC1.16, U2.4 |
| RS_R | IC1.15, U2.1 |
| RS_DIR | IC1.11, U2.2, U2.3, R2.1 |
| TERM (R3 prema JP1) | JP1.2, R3.2 |

Neiskorišteni pinovi: IC1.7, IC1.9, IC1.10, IC1.12, IC1.14, IC1.22, U1.4, J3.4, J3.5, J3.6, J4.3, J4.4.

RS_DIR visoko: predaja, nisko: prijem; pull-down R2 drži sabirnicu u prijemu dok MCU ne postavi pin. Zatvarač 120 Ω
se uključuje jumperom JP1 samo na ploči na kraju sabirnice.

## Čvor 1: Zigbee (`cvor-zigbee`)

Oznake: IC1, U1, J1 i J2 kao gore, J3 i J4 mikroBUS za **senzor** (gornja strana), J5 i J6 mikroBUS za **E18 adapter**
(donja strana, pin 1 je prema donjoj ivici ploče), J7 stezaljka 4 pina (3 +5 V, 4 GND), R1 10 kΩ, R4 330 Ω, R5 i R6
4,7 kΩ (DNP), C1 do C3 10 µF, C4 do C7 100 nF, C8 100 µF (elektrolitski, THT, + pin je pin 1), D1 LED. E18 modul nije na ploči, nego na adapteru.

| Mreža | Pinovi |
|---|---|
| +5V | U1.1, U1.3, J4.7, J6.7, J7.3, C1.1, C6.1 |
| +3V3 | IC1.13, IC1.28, U1.5, J1.2, J3.7, J5.7, R1.1, R5.2, R6.2, C2.1, C4.1, C5.1, C7.1, C8.1 |
| GND | IC1.8, IC1.19, IC1.27, U1.2, J1.3, J2.3, J3.8, J4.8, J5.8, J6.8, J7.4, C1.2, C2.2, C3.2, C4.2, C5.2, C6.2, C7.2, C8.2, D1.1 |
| MCLR | IC1.1, J1.1, R1.2 |
| ICSP_PGD | IC1.4, J1.4 |
| ICSP_PGC | IC1.5, J1.5 |
| DBG_TX | IC1.2, J2.1 |
| DBG_RX | IC1.3, J2.2 |
| VCAP | IC1.20, C3.1 |
| LED | IC1.21, R4.1 |
| LED_A (anoda D1 preko R4) | R4.2, D1.2 |
| MB_AN | IC1.23, J3.1 |
| MB_RST | IC1.26, J3.2 |
| MB_CS | IC1.6, J3.3 |
| MB_PWM | IC1.24, J4.1 |
| MB_INT | IC1.25, J4.2 |
| MB_SCL | IC1.17, J4.5, R5.1 |
| MB_SDA | IC1.18, J4.6, R6.1 |
| ZB_TX | IC1.16, J6.4 |
| ZB_RX | IC1.15, J6.3 |

Neiskorišteni pinovi: IC1.7, IC1.9, IC1.10, IC1.11, IC1.12, IC1.14, IC1.22, U1.4, J3.4, J3.5, J3.6, J4.3, J4.4, J5.1, J5.2, J5.3, J5.4, J5.5, J5.6, J6.1, J6.2, J6.5, J6.6, J7.1, J7.2.

ZB_TX i ZB_RX su UART pinovi PIC-a (RB7 i RB6, remapabilni preko PPS), pa se smjer može promijeniti u firmveru.

## Kontrolna lista prije narudžbe

1. ERC i DRC bez grešaka na obje ploče (urađeno, ponovljeno za v1.1).
2. Pinovi PIC24FJ64GA702 odgovaraju tabeli 3 datasheeta (28-pin SOIC); VCAP kondenzator je uz pin 20 i spojen na masu.
3. JTAG isključen u konfiguraciji (pinovi 17 i 18 su I2C1).
4. SN65HVD72DR i 10 µF (CL21A106KAYNNNE) trenutno nisu na stanju kod Mousera; zamjene su u BOM fajlovima.
5. Prije prve upotrebe: provjeriti multimetrom kratke spojeve među 5 V, 3,3 V i GND.
