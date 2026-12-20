# Scenario i checklista za završnu demonstraciju

Korak po korak tok prezentacije (oko 10 minuta) i lista provjera koju prolazimo prije nje. Pokretanje
sistema je u [`run-system.md`](run-system.md), pravila MQTT-a u [`mqtt-contract.md`](mqtt-contract.md),
entiteti komfora u [`../comfort/README.md`](../comfort/README.md).

Stanje ovog dokumenta: komfor je popunjen prema onome što radi danas. Dijelovi označeni **(dopuniti)**
čekaju sigurnost (#19), energiju (#56–#59) i automatizacije u HA (#22); vlasnici ih dopune kad njihov
dio proradi, i tek tada ga stavljaju u scenario.

## Uloge

| Ko | Zadatak na demonstraciji |
|---|---|
| Komfor (Luka) | vodi prezentaciju, rasvjeta, senzori sobe, dashboard |
| Sigurnost | alarm i senzori (dopuniti) |
| Energija | grijač, prisustvo, struja (dopuniti) |

## Oprema

- [ ] Laptop sa Dockerom (Mosquitto + Home Assistant), punjač
- [ ] Tri ploče (komfor, sigurnost, energija) sa napajanjem i USB kablovima
- [ ] Ethernet switch + po jedan Ethernet kabl po ploči i jedan za laptop (dok rade tri ploče, vidi *IP plan* u `mqtt-contract.md`)
- [ ] Maketa sa lampom (DALI), senzorima sobe (HS3001, VEML6035) i žicama na I2C1
- [ ] Produžni kabl, rezervni USB kabl, rezervni Ethernet kabl

## Priprema (30 minuta prije)

1. Spoji switch, laptop (`192.168.50.1`) i ploče (`.2`, `.3`, `.4`), vidi [`ethernet-setup.md`](ethernet-setup.md).
2. Pokreni broker i HA: `cd homeassistant && docker compose up -d`. HA je na `http://localhost:8123`.
3. U HA otvori dashboard *Kućna automatizacija* i ostavi ga na stranici *Pregled*.
4. Uključi ploče. Pričekaj ~10 s i provjeri da sve rade:
   ```bash
   docker exec mosquitto mosquitto_sub -t 'komfor/#' -C 5 -v
   ```
   Mora doći `komfor/status online`, pa `komfor/uptime`, `komfor/temperature`, `komfor/vref_mv`.
5. Ako je `komfor/temperature 205.000`, pritisni RESET na ploči komfora.
6. `komfor/i2c_scan` mora pokazati `29` i `44`. Ako piše `none`, vidi *Plan B*.

## Scenario

| # | Šta radimo | Šta se vidi | Ako ne radi |
|---|---|---|---|
| 1 | Pokaži dashboard *Pregled*: tri ploče, jedan sistem | tile-ovi komfora s vrijednostima; Sigurnost i Energija po stanju | osvježi stranicu; provjeri `komfor/status` |
| 2 | **LED na ploči** prebaci prekidačem u HA | LED na ploči reaguje, stanje se vraća u HA | `komfor/led/set` ručno: `mosquitto_pub -t komfor/led/set -m ON` |
| 3 | Pritisni **taster 1 i 2** na ploči | `komfor/button1/2` na dashboardu, na stranici *Komfor* | provjeri retained `config` poruke u `homeassistant/#` |
| 4 | **Temperatura i vlažnost:** zagrij senzor dlanom | grafik na stranici *Komfor* raste | `komfor/i2c_scan`; provjeri SDA/SCL i 3,3 V |
| 5 | **Svjetlost:** zakloni pa osvijetli senzor telefonom | `komfor/room_lux` pada i raste | isto kao korak 4 |
| 6 | **Ventilator:** uključi i mijenjaj brzinu u HA | ventilator se vrti, brzina prati slajder | `mosquitto_pub -t komfor/fan/pct/set -m 60`; provjeri 12 V napajanje i zajedničku masu |
| 7 | **Rasvjeta (DALI):** uključi i zatamni slajderom | lampa reaguje (kad #16 proradi) | **(dopuniti)** poslije provjere sabirnice i lampe |
| 8 | **Bežična veza (Zigbee):** na stranici *Komfor* u kartici *Zigbee* upiši poruku u „Modul 1 šalje“ | ista poruka se pojavi u „Modul 2 primio“ (i obrnuto sa „Modul 2 šalje“) | `komfor/zigbee/zb1/send` ručno; provjeri da su oba modula u mreži (`comfort/README.md`, *Zigbee*) |
| 9 | **Sigurnost:** okini alarm | **(dopuniti)** | **(dopuniti)** |
| 10 | **Energija:** prisustvo ili grijač | **(dopuniti)** | **(dopuniti)** |
| 11 | **Automatizacija između podsistema** (#22): npr. alarm uključuje svjetla, prisustvo uključuje grijanje | **(dopuniti)** | **(dopuniti)** |

Oba Zigbee modula su trenutno na istoj ploči (soketi 2 i 4), pa korak 8 pokazuje bežični prijenos između dva
modula, a ne zaseban bežični čvor u prostoriji.

## Checklista neposredno prije početka

- [ ] Sve tri ploče napajane, `mosquitto_sub -t '#' -C 20 -v` pokazuje poruke svih podsistema
- [ ] Nema dva klijenta s istim `client_id` (uptime se ne resetuje)
- [ ] HA dashboard otvoren, svi tile-ovi pokazuju brojeve (ne `Unknown`)
- [ ] Senzori sobe spojeni, `komfor/i2c_scan` pokazuje `29` i `44`
- [ ] Lampa i DALI sabirnica napajani i povezani (kad bude spremno)
- [ ] Svaki član zna svoj dio i korake iz tabele
- [ ] Probno prolaženje scenarija bar jednom uz mjerenje vremena

## Plan B

| Problem | Šta radimo |
|---|---|
| Nema mreže, ploča se ne javlja | provjeri switch i adrese; isključi napajanje ploče 15 s i ponovo uključi |
| HA se ne podiže | pokaži iste podatke u terminalu: `docker exec mosquitto mosquitto_sub -t 'komfor/#' -v` |
| Senzori sobe ne rade | pokaži temperaturu čipa (`komfor/temperature`) i tastere/LED kao dokaz rada firmvera |
| Dio hardvera otkazao | zadržati redoslijed, izostaviti taj korak i reći šta bi pokazao; ne popravljati uživo |
| Cijela maketa ne radi | snimak ekrana ili video probne vožnje kao rezerva (snimiti na probi) |
