# Home Assistant + Mosquitto

`docker-compose.yml` je **referentni** opis postavke (Mosquitto 2.1.2 na `0.0.0.0:1883`, Home Assistant). Prije prvog pokretanja uporedi s kontejnerima koji vec rade i postavi `HA_CONFIG_DIR` na postojeci HA config direktorijum.

Automatizacije izmedju podsistema (npr. alarm -> svjetla, energija -> grijanje) idu **ovdje** (u HA), ne direktno izmedju ploca.
