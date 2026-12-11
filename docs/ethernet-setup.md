# Ethernet i MQTT: postavka komfor ploče

## Mreža

| Čvor | Adresa |
|---|---|
| Laptop (enp7s0) | 192.168.50.1/24 |
| STM32 komfor | 192.168.50.2 |
| Broker (Mosquitto) | 192.168.50.1:1883 |

Ako NetworkManager profil ne postoji:

    sudo nmcli connection add type ethernet ifname enp7s0 con-name stm32 ipv4.method manual ipv4.addresses 192.168.50.1/24

Ako enp7s0 izgubi adresu:

    sudo nmcli connection up stm32

## Flash

    make -C firmware -j4
    pkill openocd
    openocd -f interface/cmsis-dap.cfg -c "transport select swd" -f target/stm32f4x.cfg -c "program firmware/build/komfor.elf verify reset exit"

Firmver sam oporavlja PHY poslije reseta (`App/core/phy_recover.c`, PR #50), pa izvlačenje USB kabla obično nije potrebno. Ako ipak nema mreže poslije fleša (zelena LED na RJ45 brzo blinka), izvuci USB kabl ploče i vrati ga poslije oko 15 s.

## Provjera

    ip -br addr show enp7s0
    ping -c 3 192.168.50.2
    docker exec mosquitto mosquitto_sub -t 'komfor/#' -v
    docker exec mosquitto mosquitto_sub -t 'homeassistant/#' -v

U Home Assistantu: Settings → Devices & services → MQTT → Devices → "STM32 gateway" (prekidač Svjetlo, senzor Uptime).

## Dijagnostika

- Zelena LED na RJ45 brzo blinka i ništa ne stiže: PHY je u lošem stanju, treba potpuno isključiti napajanje ploče.
- `ip -s link show enp7s0` pokazuje greške na strani laptopa.
