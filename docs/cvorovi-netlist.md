# Mini PCB čvorovi: popis veza za KiCad

Popis mreža za šeme iz [`cvorovi-pcb.md`](cvorovi-pcb.md), po jedan za svaki čvor. Oznake dijelova su
prijedlog i prepisuju se u KiCad. Pinovi PIC24FJ64GA702 su za kućište **SOIC-28**.

Pravila: sve mreže "3V3" i "GND" su zajedničke za čvor. `NC` znači da pin ostaje nespojen. Prije prvog
ERC-a provjeriti pinove E18 modula (priručnik) i AP2112K (datasheet), jer ih nisam sve provjerio.

## mikroBUS slot (isti na oba čvora)

Dva zaglavlja 1×8: **J4** (lijevo, pinovi 1 do 8 = mikroBUS pinovi 1 do 8) i **J5** (desno, pinovi 1 do 8
= mikroBUS pinovi 16 do 9). Isti redni broj na J4 i J5 je isti red na clicku.

| Red | J4 (lijevo) | J5 (desno) |
|---|---|---|
| 1 | AN | PWM |
| 2 | RST | INT |
| 3 | CS | RX |
| 4 | SCK | TX |
| 5 | MISO | SCL |
| 6 | MOSI | SDA |
| 7 | +3,3 V | +5 V |
| 8 | GND | GND |

| Mreža | Pinovi |
|---|---|
| MB_AN | J4.1, U1.23 (RB12) |
| MB_RST | J4.2, U1.26 (RB15) |
| MB_CS | J4.3, U1.6 (RB2) |
| MB_PWM | J5.1, U1.24 (RB13) |
| MB_INT | J5.2, U1.25 (RB14) |
| MB_SCL | J5.5, U1.17 (RB8), R4 (4,7 kΩ prema 3V3, opciono) |
| MB_SDA | J5.6, U1.18 (RB9), R5 (4,7 kΩ prema 3V3, opciono) |
| 3V3 | J4.7 |
| 5V | J5.7 |
| GND | J4.8, J5.8 |
| NC | J4.4, J4.5, J4.6, J5.3, J5.4 |

## Zajedničko za oba čvora

| Mreža | Pinovi |
|---|---|
| 5V | J1 (napajanje), U3.1 (VIN), U3.3 (EN), C2 (10 µF prema GND), J5.7 |
| 3V3 | U3.5 (VOUT), C3 (10 µF prema GND), U1.13, U1.28, C4 i C5 (100 nF uz pinove 13 i 28), R1 (10 kΩ), J2.2, J4.7 |
| GND | J1, U3.2, U1.8, U1.19, U1.27, C1, C2, C3, C4, C5, J2.3, J3.3, J4.8, J5.8 |
| MCLR | U1.1, R1 (10 kΩ prema 3V3), J2.1 |
| ICSP_PGD | U1.4 (RB0), J2.4 |
| ICSP_PGC | U1.5 (RB1), J2.5 |
| VCAP | U1.20, C1 (10 µF prema GND), trag do 6 mm |
| DBG_TX | U1.2 (RA0), J3.1 |
| DBG_RX | U1.3 (RA1), J3.2 |

Oznake: U1 PIC24FJ64GA702-I/SO, U3 AP2112K-3.3 (SOT-23-5: 1 VIN, 2 GND, 3 EN, 4 NC, 5 VOUT), J2 ICSP 1×5
(1 MCLR, 2 3V3, 3 GND, 4 PGD, 5 PGC), J3 debug UART 1×3 (1 TX, 2 RX, 3 GND). U1.4 i U1.5 su pinovi
PGED1 i PGEC1, pa u konfiguraciji izabrati taj par. Neiskorišteni U1.7, U1.9, U1.10, U1.12 i U1.14 su NC (na čvoru 1 i U1.11, na čvoru 2 i U1.22).

## Čvor 1: Zigbee

Dodatne oznake: U2 E18-MS1PA2-IPX, SW1 taster NWK_KEY, D1 RUN, D2 NWK, D3 napajanje (3V3), R2, R3, R6
otpornici za LEDove (330 Ω), J6 CC Debugger 1×5 (opciono, 1 GND, 2 3V3, 3 DC, 4 DD, 5 RESET).

| Mreža | Pinovi |
|---|---|
| ZB_RX | U1.16 (RB7, U1TX), U2.10 (P1.5) |
| ZB_TX | U1.15 (RB6, U1RX), U2.11 (P1.4) |
| ZB_RST | U1.21 (RB10), U2.24 (RESET), J6.5 |
| ZB_KEY | U1.22 (RB11, otvoreni kolektor), U2.6 (P1.7, NWK_KEY), SW1 (drugi kraj na GND) |
| ZB_DC | U2.3, J6.3 |
| ZB_DD | U2.4, J6.4 |
| ZB_RUN | U2.12 (RUN_LED, aktivan nisko), D1 katoda; D1 anoda na R2, R2 na 3V3 |
| ZB_NWK | U2.13 (NWK_LED, aktivan nisko), D2 katoda; D2 anoda na R3, R3 na 3V3 |
| 3V3 (dodatno) | U2.2 (VCC), C6 (100 nF uz U2.2), J6.2, D3 anoda preko R6 |
| GND (dodatno) | U2.1, ostali GND pinovi modula po priručniku, D3 katoda, SW1, J6.1 |
| NC | U1.11, U2.5, U2.7 |

Provjeriti: U2.10 i U2.11 su UART pinovi, ali smjer (TX ili RX) priručnik označava nedosljedno; ako
se na adapteru pokaže suprotno, zamijeniti ZB_RX i ZB_TX. Ako E18 nema interni pull-up na NWK_KEY,
dodati 10 kΩ između ZB_KEY i 3V3.

## Čvor 2: RS-485

Dodatne oznake: U2 SN65HVD72D, J1 vijčana stezaljka 4 pina (1 A, 2 B, 3 +5 V, 4 GND), JP1 jumper i R7
(120 Ω) u seriji između A i B, R8 (100 kΩ), D1 statusna LED sa R2 (330 Ω).

| Mreža | Pinovi |
|---|---|
| RS_D | U1.16 (RB7, U1TX), U2.4 (D) |
| RS_R | U1.15 (RB6, U1RX), U2.1 (R) |
| RS_DIR | U1.11 (RB4), U2.2 (RE), U2.3 (DE), R8 (100 kΩ prema GND) |
| RS_A | U2.6, J1.1, JP1.1 |
| RS_B | U2.7, J1.2, R7 (drugi kraj na JP1.2) |
| LED | U1.21 (RB10), R2, D1 anoda; D1 katoda na GND |
| 3V3 (dodatno) | U2.8 (VCC), C6 (100 nF uz U2.8) |
| GND (dodatno) | U2.5, J1.4 |
| 5V (dodatno) | J1.3 |
| NC | U1.22 |

RS_DIR visoko: predaja, nisko: prijem; pull-down R8 drži sabirnicu u prijemu dok MCU ne postavi pin.
Zatvarač 120 Ω se uključi jumperom samo na ploči na kraju sabirnice. Opciono: TVS za zaštitu A i B.

## Kontrolna lista prije ERC-a

1. Svih 28 pinova U1 je navedeno gore (spojen ili NC), nijedan nije izostavljen.
2. Pinovi E18 modula i AP2112K su provjereni u priručniku odnosno datasheetu.
3. Razmak između redova mikroBUS zaglavlja izmjeren (iz sjećanja 22,86 mm, nije provjereno).
4. VCAP kondenzator je uz pin 20 i vezan na masu, ne na VDD.
5. JTAG isključen u konfiguraciji (pinovi 17 i 18 su I2C1).
