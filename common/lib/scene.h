/*
 * Scene komfora: svaka scena je skup postavki (ciljna temperatura, nivo DALI svjetla, nivo LED trake).
 * Biranje scene postavlja sve odjednom; poslije toga ruzne promjene iz Home Assistanta rade normalno i
 * scena ih ne prepisuje dok se scena ponovo ne izabere. Bez HAL-a, pa se testira na racunaru.
 *
 * Ne mijenja se: da li je regulacija temperature ukljucena (prekidaci Grijac i Hladjenje), to ostaje
 * odluka korisnika. Scena postavlja samo cilj.
 */
#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>

typedef struct {
  const char *name;    /* ASCII bez navodnika: ide u JSON discovery select-a i u MQTT stanje */
  int32_t target_mC;   /* ciljna temperatura u tisucinkama stepena, 15000..35000 */
  uint8_t dali_pct;    /* 0 = ugasena, inace 1..100 % */
  uint8_t strip_pct;   /* 0 = ugasena, inace 1..100 % */
} scene_t;

#define SCENE_COUNT 5

/* Scena po indeksu 0..SCENE_COUNT-1, NULL za neispravan indeks. */
const scene_t *scene_get(int idx);

/* Indeks scene po imenu (tacno poklapanje, velika i mala slova bitna), -1 ako ne postoji. */
int scene_find(const uint8_t *text, uint16_t len);

#endif /* SCENE_H */
