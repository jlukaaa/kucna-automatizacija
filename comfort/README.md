# Podsistem: komfor

Gateway ploča **MikroE Fusion for STM32 v8** (STM32F407ZGT6): Ethernet (RMII + LAN8720A) → lwIP → MQTT → Mosquitto → Home Assistant.

- Firmver je zajednicki za sve podsisteme: [`../firmware/`](../firmware/) (`komfor.ioc` je izvor istine za pinove i takt)
- Kod komfora: [`../firmware/App/comfort/`](../firmware/App/comfort/); struktura i novi moduli: [`docs/architecture.md`](../docs/architecture.md)
- MQTT namespace: `komfor/`, `uniq_id` prefiks: `komfor_`
- Build: `make -C firmware -j4`
- Flash: `openocd -f interface/cmsis-dap.cfg -c "transport select swd" -f target/stm32f4x.cfg -c "program firmware/build/komfor.elf verify reset exit"`

## Poznata ogranicenja

- Poslije reseta MCU-a PHY zna ostati u losem stanju (RX mrtav); privremeno rjesenje je potpuno iskljucivanje napajanja ploce (vidi issue o PHY resetu).
