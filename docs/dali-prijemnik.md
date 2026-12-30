# DALI prijemnik na mini PCB čvoru

Poslije sastanka (29. 12.) profesor je odlučio: RS-485 komunikacija ne ide u sistem, a na ploči sa PIC-om se pravi **DALI
prijemnik** (čvor 3). Gateway (STM32 ploča komfora) šalje DALI okvir, a PIC ga dekodira i **PWM-om na ploči** upravlja LED
diodom ili trakom. Ploča je treća, nova (`cvor-dali`); Zigbee i RS-485 (v1.1) ostaju kakve jesu. Hardverski dio (tranzistor) je u [`cvorovi-pcb.md`](cvorovi-pcb.md), odjeljak čvor 3.

```mermaid
flowchart LR
  HA["Home Assistant / MQTT"] --> GW["STM32 komfor: dali.c (predajnik)"]
  GW --> C1["DALI 2 click, socket 1 (PE11 TX)"]
  C1 == "DALI sabirnica, 2 žice + napajanje sabirnice" === C2["DALI click u slotu čvora 3 (INT = RX)"]
  C2 --> PIC["PIC24FJ64GA702: dali_rx, dali_ctrl"]
  PIC -- "PWM (RB4)" --> Q["Q1 MOSFET"] --> LED["LED / traka"]
```

Ništa se ne mijenja na STM32 strani: `komfor/dali/set` i `komfor/dali/bri/set` već šalju okvir (broadcast DAPC,
nivo 0 do 254). Čvor samo prima.

## Šta radi čvor

1. Svaka promjena nivoa na RX pinu (RB14, mikroBUS INT) javlja se u prekidu: `dali_rx_edge(vrijeme_us, nivo)`.
2. Glavna petlja zove `dali_rx_poll(...)`; kad je pun ispravan okvir (17 bita, adresa + naredba) vraća ga.
3. `dali_ctrl_apply(&ctrl, adresa, naredba)` provjeri da li je okvir za ovaj čvor i izračuna nivo 0 do 254.
4. `dali_level_to_duty(nivo, PERIOD)` daje duty PWM-a (**linearno**: nivo 127 je oko 50 %), upisuje se u tajmer (MCCP, izlaz na RB4 preko PPS-a).
5. Statusna LED (RB10) bljesne na svaki ispravan okvir.

Isto u kodu (skica, PIC firmver se piše posebno):

```c
static dali_rx_t rx;
static dali_ctrl_t ctrl;

void init(void) {
  dali_rx_init(&rx, 0 /* 1 ako je click invertuje */);
  dali_ctrl_init(&ctrl, DALI_CTRL_NO_ADDR, 0); /* odaziva se na broadcast */
}
void cn_isr(void) { dali_rx_edge(micros(), PORTBbits.RB14); } /* promjena stanja RB14 */

void loop(void) {
  uint8_t a, d;
  if (dali_rx_poll(&rx, micros(), &a, &d) && dali_ctrl_apply(&ctrl, a, d)) {
    pwm_set(dali_level_to_duty(ctrl.level, PWM_PERIOD));
  }
}
```

`micros()` je sat u mikrosekundama (npr. 16-bitni tajmer sa proširenjem ili 32-bitni par); smije se preliti. Dok se
`dali_rx_poll` izvršava, prekid na RB14 treba biti zabranjen ili se oba zovu iz istog konteksta. Preporuka za PWM
frekvenciju je nekoliko kHz (traka na STM32 strani radi na 25 kHz).

## Biblioteke (HAL-free, isti kod na PIC-u i u testovima na računaru)

| Fajl | Šta |
|---|---|
| `common/lib/dali_frame.{c,h}` | već postoji: slanje (kodiranje okvira); trebaju i čvoru za `DALI_CMD_*` i adrese |
| `common/lib/dali_rx.{c,h}` | dekoder Manchestera iz vremena ivica; odbacuje kratke i duge okvire, smetnje i start bit 0; izdrži sat predajnika ±10 % i smetnju vremena ivica do 40 µs |
| `common/lib/dali_ctrl.{c,h}` | adresiranje (kratka adresa, grupa, broadcast), DAPC, `OFF`, `UP`, `DOWN`, `STEP_UP`, `STEP_DOWN`, `RECALL_MAX`, `RECALL_MIN`, nivo u duty |
| `tests/c/test_dali_rx.c`, `tests/c/test_dali_ctrl.c` | `make -C tests/c test`; okvir iz `dali_encode_forward` se vraća kroz dekoder za sve adrese i naredbe |

Pojednostavljenja: nema fade-a (nivo se mijenja odmah), UP/DOWN su korak od 16, nema konfiguracionih naredbi, scena ni
upita, **nema odgovora (backward frame)**; nije potrebno za zadatak. Nivo je linearan u duty (pravi DALI driveri
koriste logaritamsku krivu), pa HA procenat odgovara svjetlini bez dodatnog preračunavanja.

## Hardver

- **Click:** DALI 2 (MIKROE-2672) šalje na RST, prima na INT, PWM pad nije spojen; jumper JP2 na 3,3 V. Stariji
  DALI click (MIKROE-1297) ima RX na INT (J1 u zadanom položaju); gejt je na RB4, pa J1 ne smeta.
- **Polaritet RX:** click ima optokapler, pa je moguće da je mirna linija na RX pinu nisko. To se rješava jednim
  parametrom (`dali_rx_init(&rx, 1)`), bez izmjene ploče; provjeriti osciloskopom pri prvom pokretanju.
- **TX pin (RB15):** čvor ne šalje; pin ostaje izlaz u istom mirnom nivou kao na STM32 strani (`dali.c`, mirna linija
  visoko), da click ne spusti sabirnicu.
- **Napajanje sabirnice:** oba clicka su samo optokapleri i ne daju struju. Sabirnica treba izvor od oko 12 do 16 V sa
  ograničenjem struje (DALI standard: do 250 mA), a click podnosi 0 do 24 V i uzima 1,6 do 2 mA. Za probu je
  dovoljan adapter sa serijskim otpornikom; vrijednost i snagu otpornika odrediti prema shemi clicka i potvrditi sa
  profesorom prije spajanja (#16).
- **LED traka:** napaja se iz zasebnog adaptera (npr. 12 V); minus adaptera mora biti spojen na GND ploče, a plus ide
  direktno na traku. Q1 spušta minus trake. Osigurač 2 do 3 A na plusu trake.

## Plan rada

| Korak | Ko | Stanje |
|---|---|---|
| Biblioteke `dali_rx` i `dali_ctrl` + testovi | Luka | gotovo (ovaj PR) |
| Ploča čvor 3 (`cvor-dali`): kopija `cvor-rs485` bez RS-485 dijela, plus Q1, R2, R3; ERC i DRC, Gerber, BOM, PDF | Luka | otvoreno; rok 15. 1. |
| Slanje paketa profesoru: Zigbee i RS-485 v1.1 (spremno) + DALI | Luka | otvoreno |
| PIC firmver (tajmer, CN prekid, MCCP PWM, status LED) u MPLAB X / XC16 | Luka | otvoreno, poslije ploče |
| Napajanje DALI sabirnice, probni spoj STM32 click, čvor 2 click | Luka | otvoreno (#16) |
| Provjera osciloskopom: okvir na INT pinu, PWM na RB4 | Luka | otvoreno |

PIC firmver se do dolaska ploče može probati na sličnom MCU-u ili na STM32 (isti `dali_rx`), jer je logika bez HAL-a.
