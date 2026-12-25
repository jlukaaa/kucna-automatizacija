# EasyTFT displej na Fusion v8 (probno spajanje)

Displej: EasyTFT (MIKROE-1142), 2,83" 320x240, ILI9341, 8-bitni paralelni (8080) interfejs, otporni touch.
Nema DISCON konektor, pa se zicama spaja na DISCON konektor **J2** Fusion v8 ploce. Signali sa J2 idu
preko SiBRAIN kartice (STM32F407ZG) na obicne GPIO pinove, bez FSMC-a. Ista kartica je na sve tri ploce,
pa isto spajanje vazi za svaku.

## Spajanje

Raspored CN1 (pin 1 je kvadratni pad kod RD):

| CN1 pin | Signal | J2 pin | STM32 pin |
|---|---|---|---|
| 1 | RD | 29 (LCD-RD#) | PF14 |
| 2 | WR | 32 (LCD-WR#) | PF15 |
| 3 | GND | 40 (i 2) | masa |
| 4 | VCC | 39 (VCC-3V3) | 3,3 V |
| 5, 7, 18 | NC | ne spaja se | - |
| 6 | RS (D/C) | 34 (LCD-D/C#) | PF13 |
| 8 | CS | 31 (LCD-CS#) | PF12 |
| 9 do 16 | D0 do D7 | 27, 28, 25, 26, 23, 24, 21, 22 | PG0 do PG7 |
| 17 | RST | 33 (LCD-TFT-RST#) | PF11 |
| 19 | +5V | nema na J2, vanjski 5 V (npr. 5 V pin mikroBUS socketa) | - |
| 20 | BPWM | GND | - |

Pozadinsko osvjetljenje: pin +5V mora biti napojen, a **BPWM mora biti na GND** (provjereno na ploci:
svjetlo se pali kad je BPWM na GND, nespojen ga ne pali). Touch je otporni i na CN3 (1x4, pin 1 je kvadratni
pad): XR, YU, XL, YD. Ne spaja se u prvom koraku; predvidjeni pinovi su PA0, PF4, PF5, PF6 (analogni header
ploce). Pin GPO (J2 pin 36) ne koristiti, jer je to PE10 koji dijeli pin sa INT-om mikroBUS socketa 5.

Neparni pinovi J2 su desna kolona, parni lijeva, a pin 1 je dolje desno. Taj raspored vazi za sve J2 pinove u
tabeli iznad.

Za trajno spajanje (umjesto zica) je dovoljan perfboard sa zenskim 2x20 headerom koji ide u J2 i muskim
1x20 i 1x4 headerom prema displeju; veze su iste kao u tabeli.

## Probni drajver

`App/comfort/tft.c` inicijalizuje ILI9341 i crta 8 traka boja (crvena, zelena, plava, bijela, crna, zuta,
cijan, magenta), a u donjem redu 16 polja koja prikazuju ocitani ID cipa (bijelo = 1). Za ILI9341 je to
`0x9341`, tj. `1001 0011 0100 0001`. Uključuje se sa `TFT_ENABLE 1` u `App/comfort/tft.h`; po defaultu je
`0` i modul ne dira pinove.

Ako su crvena i plava zamijenjene, u `tft.c` promijeniti `TFT_MADCTL` sa `0x28` na `0x20`. Ako slika nije
okrenuta kako treba, mijenja se isti parametar (bitovi MY, MX, MV).

## Dashboard

Kad se displej prepozna (ID `0x9341`), probni uzorak ostaje `TFT_SPLASH_MS` (3 s), pa se pokaze dashboard iz
`common/lib/tft_ui.c`: zaglavlje sa vremenom rada i 6 plocica (temperatura i vlaznost sa HS3001,
osvijetljenost sa VEML6035, ventilator, DALI svjetlo, status MQTT-a). Osvjezava se dvaput u sekundi, a
iscrtava se samo polje koje se promijenilo. Ako senzor nije spojen, plocica pokazuje `--`, a ventilator i
DALI pokazuju `OFF` kad su ugaseni.

Iscrtavanje je odvojeno od drajvera (`tft_hw_fill`, `tft_hw_window`, `tft_hw_pixel`), pa se testira na
racunaru: `make -C tests/c test`. Za sliku izgleda: `UI_DUMP=slika.ppm tests/c/build/test_tft_ui`.
Font je 5x7 (velika slova, cifre i osnovni znakovi, bez dijakritika).
