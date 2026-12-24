# Režimi rada i prioriteti podsistema

Sva tri podsistema rade istovremeno, a **režim rada** određuje čija odluka ima prednost. Ovo je
prijedlog za dogovor (sigurnost #19, energija #20, komfor); dok ga svi ne potvrde, ništa u firmveru
ne zavisi od njega.

## Režimi

| Režim | Kad je aktivan | Ko ima prioritet | Komfor | Efikasnost | Sigurnost |
|---|---|---|---|---|---|
| 1. Niko nije kod kuće | sistem naoružan | sigurnost | isključen: ne upravlja rasvjetom, ventilatorom ni grijanjem | štednja: niža zadana temperatura | nadzor i alarm |
| 2. Ulazak | naoružan, ulaz otkriven | sigurnost | isključen | štednja | čeka šifru ili NFC; alarm ako ne stigne |
| 3. Neko je kod kuće | razoružano šifrom ili NFC karticom | **komfor** | uključen: rasvjeta, ventilator i grijanje na komfornu temperaturu | radi u pozadini, ne ide protiv komfora | pasivan nadzor |

Prelazi: 1 → 2 kad se detektuje ulaz; 2 → 3 kad se unese ispravna šifra ili kartica; 3 → 1 kad se sistem
ponovo naoruža. Alarm u režimu 2 ostaje kod sigurnosti i ne ovisi o komforu.

## Pravila

1. **Efikasnost radi uvijek**, u svim režimima. Razlika je u zadanoj temperaturi: štednja u 1 i 2, komfor u 3.
2. **Komfor ne radi dok niko nije kod kuće.** Nema smisla da upravlja prostorijom koju niko ne koristi.
3. **Kad je neko kod kuće, komfor ima prednost nad efikasnošću** pri grijanju: efikasnost ne smije
   spustiti temperaturu ispod komforne dok je režim 3.
4. **PIR sam ne pali komfor.** Dok je sistem naoružan, pokret koji PIR vidi je ulazak (alarm), a ne
   "neko je kod kuće". Komfor se uključuje razoružanjem; PIR u režimu 3 služi za prisustvo unutar kuće.
5. **Relejem grijanja upravlja samo energija** (jedan vlasnik). Njena mašina stanja čita režim,
   prisustvo i temperaturu sobe i bira zadanu temperaturu. Komfor i sigurnost ne šalju komande na relej.

## Šta ko objavljuje

| Podatak | Vlasnik | Topic | Ko čita |
|---|---|---|---|
| Stanje sistema (naoružan / razoružan) | sigurnost | određuje sigurnost (#19) | komfor, energija |
| Prisustvo (PIR) | energija do spajanja, poslije komfor | `energija/soba/prisustvo/state` | sigurnost, komfor, energija |
| Temperatura sobe | komfor | `komfor/room_temp` | energija |
| Komforna zadana temperatura | otvoreno | otvoreno | energija |
| Zadana temperatura štednje | energija | otvoreno | |

## Otvorena pitanja

1. Topic i payload stanja sistema (naoružan / razoružan, i stanje ulaska iz režima 2): sigurnost.
2. Ko drži zadane temperature (komfornu i štednju) i početne vrijednosti.
3. Koliko dugo bez pokreta PIR-a dok je sistem razoružan prije povratka u štednju, ili se režim 3 mijenja samo naoružavanjem.
4. Šta komfor radi pri prelazu u režim 1: gasi rasvjetu i ventilator, ili ostavlja zadnje stanje.
5. Ponašanje releja pri gubitku MQTT veze (#59, kuka u `mqtt_app.c` uz #37).
6. Alarm u režimu 3: šta komfor radi (npr. rasvjeta se pali, ventilator staje); u `wiring-plan.md` sigurnost već upravlja rasvjetom preko HA.
