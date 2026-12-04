# Arhitektura

```mermaid
flowchart LR
  subgraph L["Laptop (Debian, Docker)"]
    MQ[(Mosquitto)]
    HA[Home Assistant]
  end
  SW{{Ethernet switch}}
  C["STM32F407 komfor<br/>LAN8720A, lwIP, MQTT"]
  S["STM32 sigurnost"]
  E["STM32 energija"]
  C --- SW
  S --- SW
  E --- SW
  SW --- MQ
  MQ --- HA
```

- Svaka ploca je **gateway** svog podsistema: cita senzore, upravlja aktuatorima i govori MQTT.
- Home Assistant dobija uredjaje automatski preko MQTT discovery-ja i sadrzi automatizacije izmedju podsistema.
- Komfor: Ethernet RMII + LAN8720A, MCO1 (PA8) daje 50 MHz referentni takt PHY-u, MQTT klijent nad lwIP-om. Detalji takta i registara su u issue-ima i `comfort/README.md`.
- Sigurnost i energija: *popuniti kad se utvrdi hardver i interfejsi* (pretpostavka: isti obrazac gateway ploca + MQTT).
