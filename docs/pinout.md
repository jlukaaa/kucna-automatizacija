# Mapa pinova i periferija

Jedan firmver na jednoj ploci znaci da podsistemi dijele iste pinove i periferije. Duplirani
pin se ne vidi dok ne zakaze, pa se ovdje evidentira **prije** nego sto se doda u CubeMX.

**Pravilo:** novi pin se prvo upise u ovu tabelu (u istom PR-u kao i `.ioc`), pa tek onda
koristi. Test `tests/py/test_pinout.py` pada ako se isti pin pojavi dva puta ili ako je pin
iz `.ioc` fajla izostavljen ovdje.

Izvor istine za trenutno stanje je `firmware/komfor.ioc`.

## Pinovi

Status: `u upotrebi` (u `.ioc`), `predlozeno` (jos nije u `.ioc`, treba potvrditi).

| Pin | Funkcija | Podsistem | Status | Napomena |
|---|---|---|---|---|
| `PH0` | OSC_IN (HSE) | zajednicko | u upotrebi | HSE 25 MHz (`HSE_VALUE`) |
| `PH1` | OSC_OUT (HSE) | zajednicko | u upotrebi | |
| `PA13` | SWDIO | zajednicko | u upotrebi | programiranje i debug |
| `PA14` | SWCLK | zajednicko | u upotrebi | programiranje i debug |
| `PA8` | RCC_MCO_1 | zajednicko | u upotrebi | 50 MHz referentni takt za PHY (LAN8720A) |
| `PA1` | ETH_REF_CLK | zajednicko | u upotrebi | Ethernet RMII |
| `PA2` | ETH_MDIO | zajednicko | u upotrebi | Ethernet RMII |
| `PA7` | ETH_CRS_DV | zajednicko | u upotrebi | Ethernet RMII |
| `PB11` | ETH_TX_EN | zajednicko | u upotrebi | Ethernet RMII |
| `PB12` | ETH_TXD0 | zajednicko | u upotrebi | Ethernet RMII |
| `PB13` | ETH_TXD1 | zajednicko | u upotrebi | Ethernet RMII |
| `PC1` | ETH_MDC | zajednicko | u upotrebi | Ethernet RMII |
| `PC4` | ETH_RXD0 | zajednicko | u upotrebi | Ethernet RMII |
| `PC5` | ETH_RXD1 | zajednicko | u upotrebi | Ethernet RMII |
| `PB0` | BTN1 (GPIO ulaz, pull-up) | komfor | u upotrebi | taster PORTB, pritisnut = 0 |
| `PB1` | BTN2 (GPIO ulaz, pull-up) | komfor | u upotrebi | taster PORTB, pritisnut = 0 |
| `PE0` | LED (GPIO izlaz) | komfor | u upotrebi | LED PORTE, prekidac "Svjetlo" u HA |
| `PB8` | I2C1_SCL | komfor | u upotrebi | mikroBUS socketi 1-3 (šema SiBRAIN-a za STM32F407ZG) |
| `PB9` | I2C1_SDA | komfor | u upotrebi | vidi `PB8` |
| `PF1` | I2C2_SCL | komfor | u upotrebi | mikroBUS socketi 4-5 (šema SiBRAIN-a za STM32F407ZG) |
| `PF0` | I2C2_SDA | komfor | u upotrebi | vidi `PF1` |
| `PD5` | USART2_TX | komfor | u upotrebi | Zigbee modul 1 (E18-MS1PA2-IPX), mikroBUS socket 2, 115200 8N1 (#17) |
| `PD6` | USART2_RX | komfor | u upotrebi | vidi `PD5` |
| `PC6` | USART6_TX | komfor | u upotrebi | Zigbee modul 2, mikroBUS socket 4; isti pinovi su i na USB-UART konektoru ploce (#17) |
| `PC7` | USART6_RX | komfor | u upotrebi | vidi `PC6` |
| `PD12` | TIM4_CH1 (PWM 25 kHz) | komfor | u upotrebi | ventilator (#13), mikroBUS PWM pin (natpis PWM na MCU kartici); podešen u kodu `App/comfort/fan.c`, ne u CubeMX-u |
| `PD13` | TIM4_CH2 (PWM 25 kHz) | komfor | u upotrebi | LED traka 12 V preko N-MOSFET-a (vidi `traka.md`); mikroBUS PWM pin (natpis PWM na MCU kartici); `App/comfort/strip.c` |
| `PE15` | RELAY1 (GPIO izlaz) | energija | u upotrebi | Relay 3 click, relej 1 (grijač), mikroBUS socket 5 RST (#56) |
| `PD7` | RELAY2 (GPIO izlaz) | energija | u upotrebi | Relay 3 click, relej 2, mikroBUS socket 5 CS (#56) |
| `PD2` | PIR_OUT (GPIO ulaz) | energija | u upotrebi | Motion click izlaz, mikroBUS socket 3 INT (#57) |
| `PB4` | PIR_EN (GPIO izlaz) | energija | u upotrebi | Motion click EN, mikroBUS socket 3 CS; slobodan jer se programira preko SWD (#57) |
| `PD1` | HEATER (GPIO izlaz) | komfor | predlozeno | relej JQC-3FF-S-Z preko BC337 za grijac 12 V (samostalna maketa komfora); `App/comfort/heater.c`; baza na 10 kΩ prema GND; nije na mikroBUS socketu |
| `PG0` | TFT D0 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG1` | TFT D1 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG2` | TFT D2 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG3` | TFT D3 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG4` | TFT D4 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG5` | TFT D5 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG6` | TFT D6 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PG7` | TFT D7 (GPIO izlaz/ulaz) | komfor | predlozeno | EasyTFT (ILI9341, 8080) spojen zicama na J2 konektor Fusion v8, probni drajver `App/comfort/tft.c`, `docs/tft-easytft.md` |
| `PF11` | TFT RST (GPIO izlaz) | komfor | predlozeno | vidi `PG0` |
| `PF12` | TFT CS (GPIO izlaz) | komfor | predlozeno | vidi `PG0` |
| `PF13` | TFT D/C (RS) (GPIO izlaz) | komfor | predlozeno | vidi `PG0` |
| `PF14` | TFT RD (GPIO izlaz) | komfor | predlozeno | vidi `PG0` |
| `PF15` | TFT WR (GPIO izlaz) | komfor | predlozeno | vidi `PG0` |
| `PF4` | TOUCH YU (Y+), ADC3_IN14 | komfor | predlozeno | otporni touch EasyTFT-a, CN3; `App/comfort/touch.c`, `docs/tft-easytft.md` |
| `PF5` | TOUCH XR (X+), ADC3_IN15 | komfor | predlozeno | vidi `PF4` |
| `PF6` | TOUCH XL (X-), ADC3_IN4 | komfor | predlozeno | vidi `PF4` |
| `PA0` | TOUCH YD (Y-), ADC3_IN0 | komfor | predlozeno | vidi `PF4` |

Sigurnost i energija: dopisati redove ovdje (isti format: pin, funkcija, podsistem, status,
napomena), prije nego pin dodaju u CubeMX.

## Periferije bez pina

| Periferija | Ko koristi | Napomena |
|---|---|---|
| ADC1 (kanali TEMPSENSOR i VREFINT) | komfor | polling, `adc_read_channel()` u `App/comfort/comfort.c`; novi kanali drugih podsistema idu preko istog ADC1 (ne preko drugog bez dogovora) |
| ADC3 (kanali 0, 4, 14, 15) | komfor | touch EasyTFT-a, registri direktno u `App/comfort/touch.c`; ADC1 ostaje za temperaturni senzor i VREF, pa se ne dijele |
| ETH + LwIP | zajednicko | MQTT sloj u `App/core/mqtt_app.c` |
| TIM4 (CH1 na PD12, CH2 na PD13) | komfor | PWM ventilatora (`App/comfort/fan.c`) i LED trake (`App/comfort/strip.c`), isti tajmer i frekvencija, registri direktno |
| TIM6 | komfor | DALI, 2400 Hz, `App/comfort/dali.c` |
| SysTick | zajednicko | HAL vremenska baza (`HAL_GetTick`), prioritet 15 |

Slobodno (nije zauzeto u CubeMX projektu): ostali tajmeri (PD14 i PD15 su TIM4 CH3 i CH4, također natpisani PWM), SPI, USART1 i USART3, DMA. Prije upotrebe
dopisati u tabelu iznad.

## Napomene o ploci (MikroE Fusion for STM32 v8)

- **Tasteri:** prekidac SW3 (BUTTONS) za PORTB mora biti na **LOW** da pritisak spusta pin na 0.
  PORTA tastere ne dirati dok je Ethernet spojen (PA1, PA2, PA7), isto i B11-B13: taster bi
  povukao RMII liniju i srusio vezu.
- **PORT LED-ice** (prekidaci SW4/SW5) opterecuju pin preko otpornika; za I2C pinove (PB8, PB9)
  provjeriti da LED-ice tog porta ne smetaju (isprobati sa iskljucenim).
- **VREF+** kartice nije 3,3 V, nego oko 2,05 V (preko R24 sa mreze `VREF`), pa se mjeri
  preko VREFINT-a (vidi `App/comfort/comfort.c`).
- Poslije reseta ili flesa MCU-a PHY zna ostati u losem stanju: izvuci USB na oko 15 s (issue #9).
