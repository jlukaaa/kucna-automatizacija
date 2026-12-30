# Čvor 3 (DALI): crtanje ploče u KiCadu

> Napomena: u nacrtanoj ploči su novi otpornici dobili oznake **R2 (220 Ω)** i **R3 (10 kΩ)**, jer su stari R2 i R3 obrisani. U ovom uputstvu **R7 = R2**, **R8 = R3**. Koordinate su bile plan; stvarni položaj je u `cvor-dali.kicad_pcb` (Q1 je na 120,5; 148,4).


Ploča `cvor-dali` nastaje iz `comfort/hardware/cvor-rs485/` (v1.1): RS-485 dio se briše, dodaju se Q1, R7 i R8.
Koordinate su u mm, u koordinatnom sistemu ploče (ploča je od 100,100 do 140,160, odnosno 40 × 60 mm), a izračunate su
tako da novi dijelovi ne smetaju postojećim padovima i tragovima (razmak od najmanje 0,2 mm kao `min_clearance` u projektu).
Provjera je ipak DRC u KiCadu. Pozicije se unose u Properties footprinta (`E`), polja Position X i Y i Orientation.

## Šema (`cvor-dali.kicad_sch`)

1. Kopirati mapu `cvor-rs485` u `cvor-dali`; preimenovati `.kicad_pro`, `.kicad_sch`, `.kicad_pcb` u `cvor-dali.*`. Biblioteke
   se uče iz `fp-lib-table` (relativna putanja do `comfort/hardware/lib`), pa mapa mora ostati na istom nivou.
2. Obrisati U2 (SN65HVD72), R2 (100k), R3 (120), JP1 i labele `RS_A`, `RS_B`, `RS_R`, `RS_D`. **C6 ostaje** (100 nF 3V3 – GND): vod
   +3V3 do pina 13 PIC-a ide kroz njegov čvor, pa bi brisanje prekinulo napajanje PIC-a.
3. Labelu `RS_DIR` na pinu 11 PIC-a (RB4) preimenovati u `LED_PWM`.
4. Dodati **Q1**: simbol `Device:Q_NMOS_GSD` (pin 1 G, 2 S, 3 D), footprint `Package_TO_SOT_SMD:SOT-23`, vrijednost
   `IRLML6344TRPBF`, Mouser po izboru (provjeriti stanje).
5. Dodati **R7** 220 Ω i **R8** 10 kΩ, `Device:R`, footprint `Resistor_SMD:R_0805_2012Metric`.
6. Veze: `LED_PWM` – R7.1; R7.2 – mreža `GATE`; `GATE` – Q1.G i R8.1; R8.2 – GND; Q1.S – GND; Q1.D – mreža `LED_MINUS`;
   `LED_MINUS` – J5.2 (bivše `RS_B`); J5.1 (bivše `RS_A`) – oznaka No Connect (X).
7. Na pinu 26 (RB15, `MB_RST`) ništa se ne mijenja. Pinovi RB6 i RB7 ostaju NC.
8. ERC (treba da prođe bez grešaka), pa `Tools > Update PCB from Schematic` (F8).

## Raspored (`cvor-dali.kicad_pcb`)

Prvo obrisati na ploči (select, Delete): footprinte U2, R2, R3, JP1 i **sve tragove i vije mreža RS_A, RS_B, RS_R,
RS_D, Net-(JP1-B)** (u Appearance panelu uključiti prikaz mreže, pa Select > Net, ili `Edit > Delete Net`). Ostaju: C6, svi
tragovi mreže +3V3, GND i +5V. **Ne koristiti `Cleanup Tracks and Vias` sa brisanjem visećih tragova**, jer bi uklonio
+3V3 vod prema pinu 13. Na kraju obrisati i tri GND traga bivšeg pina 5 transivera: segmenti (122,475; 149,205) do
(123,855; 149,205) i do (122,9; 150,3) preko (122,475; 149,875), te vija (124,1; 149,45).

Novi dijelovi (gornja strana, F.Cu):

| Dio | X | Y | Rotacija | Pinovi (apsolutno) |
|---|---|---|---|---|
| Q1 SOT-23 | 120,50 | 148,80 | 0° | G (119,56; 147,85), S (119,56; 149,75), D (121,44; 148,80) |
| R7 0805 | 117,00 | 147,85 | 0° | 1 (116,09; 147,85) `LED_PWM`, 2 (117,91; 147,85) `GATE` |
| R8 0805 | 118,00 | 145,40 | 90° | 1 (118,00; 146,31) `GATE`, 2 (118,00; 144,49) GND |

Tragovi i vije:

| Veza | Putanja | Širina |
|---|---|---|
| `LED_PWM` | postojeći trag do (115,8; 145,915), pa do R7.1 (116,09; 147,85); obrisati preostali dio starog traga od (115,8; 145,915) dalje | 0,25 |
| `GATE` | R7.2 → Q1.G ravno; R8.1 (118,00; 146,31) → R7.2 (117,91; 147,85) ravno | 0,25 |
| `LED_MINUS` | Q1.D (121,44; 148,80) → (121,44; 151,0) → (114,54; 151,0) → J5.2 (114,54; 154,0) | **1,0** |
| GND, izvor Q1 | Q1.S → vija (118,8; 149,75) i Q1.S → vija (119,0; 148,85), dvije vije za struju trake | 0,5 |
| GND, R8 | R8.2 (118,0; 144,49) → vija (119,4; 144,49) | 0,25 |

Vije su 0,6 / 0,3 kao u projektu; B.Cu je GND ravan, pa se poslije dodavanja pokrene ponovno punjenje zona (`B`).
Vija R8 mora biti udaljena od B.Cu traga +3V3 po y = 143,2 (ovdje je oko 1,3 mm razmaka).

Silkscreen: tekst na B.SilkS (`CVOR RS-485 v1.0 ...`, na 127,5; 141,35) promijeniti u `CVOR DALI v1.0`, uz isti ostatak.
Oznake uz stezaljku J5: 1 slobodan, 2 `LED-`, 3 `+5V`, 4 `GND`.

## Provjera i izlaz

1. DRC bez grešaka (pogledati posebno sve što dira mrežu `LED_MINUS`, +3V3 i GND oko bivšeg U2).
2. Multimetrom ili `Inspect > Net Inspector` provjeriti da je pin 13 PIC-a (+3V3) i dalje spojen na U1.5 i C2.
3. Gerber, bušenje i BOM istim postupkom kao v1.1; novi PDF dokumentacije; BOM: iz `cvor-rs485` izbaciti SN65HVD72, R2, R3, JP1, a
   dodati Q1 (IRLML6344TRPBF), R7 (220 Ω) i R8 (10 kΩ); C6 ostaje.
4. Popis veza (netlista) za čvor 3 dopisati u `cvorovi-netlist.md` iz KiCada.
5. Poslati profesoru do 15. 1. uz ostale dvije ploče.
