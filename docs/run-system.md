# Pokretanje cijelog sistema

Redoslijed od praznog laptopa do prve poruke u Home Assistantu. Arhitektura je u
[`architecture.md`](architecture.md), mrežni plan i MQTT pravila u [`mqtt-contract.md`](mqtt-contract.md).

```mermaid
flowchart LR
  P["STM32 ploča<br/>192.168.50.2"] -- "Ethernet, MQTT :1883" --- L
  subgraph L["Laptop 192.168.50.1 (Docker)"]
    MQ[(Mosquitto)]
    HA["Home Assistant :8123"]
  end
  MQ --- HA
```

## 1. Preduslovi (laptop, Debian)

| Šta | Za šta | Provjera |
|---|---|---|
| Docker + `docker compose` | Mosquitto i Home Assistant | `docker compose version` |
| `arm-none-eabi-gcc`, `make` | build firmvera | `arm-none-eabi-gcc --version` |
| `openocd` | flash preko CMSIS-DAP | `openocd --version` |
| `mosquitto-clients` | `mosquitto_sub` / `mosquitto_pub` | `mosquitto_sub --help` |
| `gcc`, `python3`, `pip` | testovi bez ploče | `gcc --version` |

## 2. Mreža

Ploča i laptop su direktno povezani Ethernet kablom (ili preko switcha), mreža `192.168.50.0/24`:
laptop `192.168.50.1` (`enp7s0`), ploča `192.168.50.2`. Postavka laptopa i NetworkManager profila je u
[`ethernet-setup.md`](ethernet-setup.md); adrese svih ploča u sekciji *IP plan* u
[`mqtt-contract.md`](mqtt-contract.md).

```bash
ip -br addr show enp7s0           # mora imati 192.168.50.1/24
```

## 3. Broker i Home Assistant

```bash
cd homeassistant
docker compose up -d
docker ps --format '{{.Names}}\t{{.Image}}\t{{.Ports}}'
```

Treba da rade `mosquitto` (port 1883) i `homeassistant` (mreža domaćina, `http://localhost:8123`).
Ako već imaš postavku u `~/ha`, preuzimanje bez gubljenja uređaja je opisano u
[`../homeassistant/README.md`](../homeassistant/README.md). MQTT integraciju u HA treba dodati
jednom: *Settings → Devices & services → Add integration → MQTT*, broker `localhost`, port `1883`.

## 4. Build i flash firmvera

```bash
make -C firmware -j4
pkill openocd
openocd -f interface/cmsis-dap.cfg -c "transport select swd" -f target/stm32f4x.cfg \
  -c "program firmware/build/komfor.elf verify reset exit"
```

Ako si mijenjao `firmware/komfor.ioc` u CubeMX-u, poslije generisanja kôda:

```bash
git checkout -- firmware/Middlewares firmware/STM32F407xx_FLASH.ld   # CubeMX šum (CRLF)
scripts/patch-makefile.sh firmware/Makefile                          # vraća naše izvore i putanje
```

## 5. Provjera da sve radi

```bash
ping -c 3 192.168.50.2
docker exec mosquitto mosquitto_sub -t 'komfor/#' -v
```

U prvih nekoliko sekundi stižu `komfor/status online`, stanje LED-a i tastera, pa svakih 5 s
`komfor/uptime`, `komfor/temperature` i `komfor/vref_mv`. U Home Assistantu: *Settings → Devices &
services → MQTT → Devices → "STM32 gateway"*. Entiteti i topici komfora su u
[`../comfort/README.md`](../comfort/README.md).

## 6. Provjere bez ploče

```bash
make -C tests/c test
pip install -r tests/requirements.txt && pytest tests/py -v
docker compose -f homeassistant/docker-compose.yml config -q
```

Isto radi CI na svakom PR-u (vidi [`testing.md`](testing.md)).

## Kad nešto ne radi

| Simptom | Šta provjeriti |
|---|---|
| Ništa ne stiže u `mosquitto_sub` | `ip -br addr show enp7s0`, pa `ping 192.168.50.2`; LED na RJ45 mora svijetliti; `docker ps` (radi li `mosquitto`) |
| `ping` prolazi, ali nema MQTT poruka | broker je na `192.168.50.1:1883` (`APP_BROKER_*` u `firmware/App/core/mqtt_app.c`); `docker logs mosquitto` |
| Uptime se resetuje, ploča se stalno ponovo spaja | dva klijenta sa istim `client_id` na istom brokeru (vidi *Pravila* u `mqtt-contract.md`) |
| `temperature 205.000` i `vref_mv 1210` | ADC je očitao zasićenu vrijednost poslije paljenja; pritisni RESET na ploči (nije greška kôda) |
| `Error: unable to find a matching CMSIS-DAP device` | ploča nije napajana ili USB kabl nije dobro spojen; provjeri kabl i pokreni ponovo |
| `CMD_DISCONNECT failed` | izvuci USB kabl ploče oko 15 s, vrati ga i flesaj ponovo |
| Poslije fleša nema mreže (RX mrtav, zelena LED brzo blinka) | od izmjene u PR-u #50 firmver sam oporavlja PHY (`App/core/phy_recover.c`); ako ipak ostane, isključi napajanje ploče na 15 s |
| U HA nema entiteta | provjeri retained `config` poruke: `docker exec mosquitto mosquitto_sub -t 'homeassistant/#' -v`; MQTT integracija mora biti dodata |
| `komfor/i2c_scan none` | senzori nisu viđeni na I2C-u; provjeri da su click-ovi dobro uglavljeni i resetuj ploču |
| `make -C firmware` javlja `undefined reference` na naš kôd | nije pokrenut `scripts/patch-makefile.sh firmware/Makefile` poslije CubeMX-a |
