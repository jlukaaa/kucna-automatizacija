# LED traka 12 V (komfor)

Jednobojna LED traka od 12 V svijetli preko PWM-a na pinu PD13 (TIM4 CH2, 25 kHz) i N-MOSFET-a kao sklopke.
U Home Assistantu se pojavljuje kao svjetlo "LED traka" sa sjajnoscu 1..100 %. Firmver je `App/comfort/strip.c`.
Poslije pokretanja je traka uvijek ugasena.

## Potrebno

| Dio | Napomena |
|---|---|
| N-MOSFET logic-level | npr. IRLZ44N, IRL540N ili STB45NF3LL (skinut sa stare maticne ploce). Obican IRF540 ili IRF520 ne ide: 3,3 V na gejtu nije dovoljno |
| otpornik 100 Ω | izmedju PD13 i gejta |
| otpornik 10 kΩ | izmedju gejta i GND (traka ne svijetli pri resetu i flesanju) |
| osigurac 2-3 A | na +12 V prema traci (klasicna 5050 traka 60 LED/m vuce oko 1,2 A po metru) |
| napajanje 12 V | isti adapter kao za grijac, masa zajednicka sa plocom |

## Spajanje

```
PD13 --[100 Ω]--+---------- gejt
                |
              [10 kΩ]
                |
GND ploce ------+---------- sors ---- GND adaptera   (zajednicka masa!)

+12 V adaptera --[osigurac]--> plus trake
minus trake -----------------> drejn
```

- Traka je low-side opterecenje: MOSFET spusta minus trake na masu. Dioda nije potrebna (traka nije induktivna).
- Bez zajednicke mase ploce i adaptera PWM ne radi ili radi nasumicno.
- Na 1-2 A MOSFET se jedva zagrije; preko oko 3 A treba hladnjak.
- Kod MOSFET-a u D2PAK kucistu (STB45NF3LL) je metalna ploca ispod kucista drejn (srednja nozica je odrezana ili ista kao ploca). Gledano sa natpisom prema sebi i nozicama dolje: lijeva nozica je gejt, desna sors.
  Prije napajanja provjeriti multimetrom (test diode drejn-sors, kratki spoj).
- Dioda drejn-sors (test diode): crveni stap na sors, crni na drejn, ocekuje se oko 0,4-0,7 V; u drugom smjeru nema provodnosti.

## Home Assistant

| Entitet | Topic (komanda / stanje) | Znacenje |
|---|---|---|
| LED traka (light) | `komfor/strip/set` / `komfor/strip` | ON / OFF; paljenje vraca zadnju sjajnost |
| sjajnost | `komfor/strip/bri/set` | 0..100 (0 gasi traku); stanje sjajnosti se ne objavljuje (HA je pamti sam, kao kod DALI-ja) |

Sjajnost je linearna u duty ciklusu (50 % PWM izgleda oku svjetlije od polovine). Po potrebi se doda korekcija.

## Provjera korak po korak

1. Bez trake: u HA ukljuciti traku (sjajnost 100 %) i izmjeriti gejt prema GND, treba oko 3,3 V (pri manjoj sjajnosti manje, jer multimetar usrednjava PWM). Ugasena: 0 V.
2. Spojiti traku preko osiguraca, ukljuciti iz HA, mijenjati sjajnost.
3. Resetovati plocu: traka mora ostati ugasena (10 kΩ na gejtu).
