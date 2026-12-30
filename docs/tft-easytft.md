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
| 3 | GND | 40 | masa (pin 2 je na ploci oznacen NC, ne spajati) |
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

Za trajno spajanje (umjesto zica) sluzi adapter `comfort/hardware/adapter-tft` (KiCad, Gerber v1.0). Ploca
ima isti raspored rupa kao displej (68 x 65 mm izmedju centara rupa, ukupno 74 x 71 mm) i vijcima M3 se
pricvrscuje na displej preko odstojnika (oko 11 mm). Displej lezi paralelno iznad adaptera, a na displeju su
zenski headeri, pa su na adapteru svi muski:

- muski 2x20 (J1, lemi se s donje strane, ide u J2 na Fusion ploci), veze kao u tabeli iznad, pin 2 nije spojen;
- muski 1x20 (J2, ide u CN1 displeja), pin 20 (BPWM) je spojen na GND;
- muski 1x4 (J3, ide u CN3 displeja: XR, YU, XL, YD);
- ugaoni muski 1x6 (J4, ispod ivice ploce): XR, YU, XL, YD, +5V, GND. Touch ide zicama sa J4 na analogni
  header (XR na PF5, YU na PF4, XL na PF6, YD na PA0), a +5V sa J4 pina 5 na 5 V pin mikroBUS socketa.

Touch ne ide preko J2 jer otporni touch trazi bar dva ADC pina, a na J2 ima samo jedan (PF7).
Razmak rupa 65 mm i pozicija CN3 su uzeti iz crteza proizvodjaca; provjeriti na pravom displeju prije izrade.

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

Dole su dva taba. **STANJE** je gornji prikaz sa pločicama, a **KONTROLE** su dugmad (rade samo uz touch):

| Dugme | Šta radi |
|---|---|
| DAN, VECER, FILM, NOC, ODSUTAN | izbor scene (`scene.md`): cilj temperature, DALI i traka; izabrana scena je narandžasta |
| TRAKA | uključuje/isključuje LED traku (zelena = svijetli) |
| `-` i `+` | cilj temperature za 0,5 °C (granice 15 do 35 °C); vrijednost u sredini |
| GRIJ | uključuje regulaciju grijanja: zeleno = uključena, crveno = relej stvarno grije |
| HLAD | uključuje hlađenje ventilatorom (zeleno = uključeno) |
| VENT | ventilator ručno (zeleno = radi) |

Dodir radi kao komanda iz Home Assistanta, pa se promjena odmah vidi i tamo (i obrnuto: promjena iz HA se vidi na
dugmadima u roku od pola sekunde). Dodir se računa kad se prst podigne; mora trajati bar 30 ms, a duži od 2 s se
ignoriše. Raspored dugmadi i događaji su u `common/lib/tft_ui.c` (`ui_hit_test`, `ui_touch`) i testirani na računaru.
Slika stranice KONTROLE: `UI_PAGE=1 UI_DUMP=kontrole.ppm tests/c/build/test_tft_ui`.

Iscrtavanje je odvojeno od drajvera (`tft_hw_fill`, `tft_hw_window`, `tft_hw_pixel`), pa se testira na
racunaru: `make -C tests/c test`. Za sliku izgleda: `UI_DUMP=slika.ppm tests/c/build/test_tft_ui`.
Font je 5x7 (velika slova, cifre i osnovni znakovi, bez dijakritika).

## Touch

Otporni touch (CN3) se spaja sa 4 zice na analogne pinove ploce, a firmver ga cita preko ADC3 (ADC1 ostaje
za temperaturni senzor cipa i VREF).

| CN3 | Signal | Pin | ADC3 kanal |
|---|---|---|---|
| 1 (kvadratni pad) | XR (X+) | PF5 | 15 |
| 2 | YU (Y+) | PF4 | 14 |
| 3 | XL (X-) | PF6 | 4 |
| 4 | YD (Y-) | PA0 | 0 |

Ukljucuje se sa `#define TOUCH_ENABLE 1` u `touch.h` (trazi `TFT_ENABLE 1`). Poslije probnog uzorka displej trazi
**kalibraciju**: dodirni i drzi sredinu pet crvenih krstova (sredina i cetiri ugla, po redu; krst pozeleni kad je tacka uzeta). Zatim dolazi
**provjera**: crtas prstom po ekranu i bijele tacke treba da prate prst; dodir na veliki zeleni OK pri dnu
otvara dashboard. Pri dnu se vide i sirove vrijednosti (`X`, `Y`, pritisak `Z`) i piksel (`PX`, y), za dijagnostiku. U zaglavlju dashboarda se tokom dodira vide koordinate u pikselima (npr. `123,045`).

- Ako niko ne dodiruje 60 s, kalibracija se preskace i dashboard radi bez touch-a.
- Kalibracija se drzi samo u RAM-u i trazi se poslije svakog resetovanja.
- Dodir se prepoznaje digitalno (Y+ sa pull-up otpornikom, X- na masi), pa radi isto na cijelom panelu. Pritisak `Z` na ekranu provjere je samo za dijagnostiku.
- Preslikavanje se racuna metodom najmanjih kvadrata iz svih pet tacaka. Ako se tacke ne slazu (greska iznad 15 px), kalibracija se ponavlja; poslije uspjeha provjera prikazuje najvecu gresku u pikselima.
- **VREF+ ove kartice je oko 2,05 V, a ploca panela se napaja sa 3,3 V**, pa bi ocitanje u gornjih ~60% opsega
  zasitilo na 4095. Zato se svaka osa mjeri dvaput, sa obrnutim polaritetom ploce, a `touch_axis_merge` spaja ta dva
  ocitanja i sam uci raspon (zbir ispravnih ocitanja). Zbog toga je prva tacka kalibracije sredina ekrana.
- Matematika (afino preslikavanje iz tacaka, medijana, pritisak) je u `common/lib/touch_cal.c`, a cijeli tok
  (kalibracija, provjera, rad) u `common/lib/touch_flow.c`; oba se testiraju na racunaru sa lazim panelom i lazim
  displejem (`make -C tests/c test`). Samo ocitavanje pinova i ADC3 je u `App/comfort/touch.c`.
