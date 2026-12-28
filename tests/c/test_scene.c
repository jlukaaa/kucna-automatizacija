#include <string.h>

#include "minitest.h"
#include "scene.h"

static int find(const char *s) {
  return scene_find((const uint8_t *)s, (uint16_t)strlen(s));
}

static void test_find(void) {
  CHECK_EQ(0, find("Dan"));
  CHECK_EQ(1, find("Vecer"));
  CHECK_EQ(4, find("Odsutan"));
  CHECK_EQ(-1, find("dan"));     /* velika i mala slova su bitna */
  CHECK_EQ(-1, find("Da"));      /* prefiks nije dovoljan */
  CHECK_EQ(-1, find("Dan "));    /* ni visak */
  CHECK_EQ(-1, find(""));
  CHECK_EQ(-1, find("Nepoznata"));
}

static void test_get(void) {
  CHECK(scene_get(-1) == NULL);
  CHECK(scene_get(SCENE_COUNT) == NULL);
  CHECK(scene_get(0) != NULL);
}

static void test_table_sane(void) {
  for (int i = 0; i < SCENE_COUNT; i++) {
    const scene_t *s = scene_get(i);
    CHECK(s->target_mC >= 15000 && s->target_mC <= 35000); /* granice termostata */
    CHECK(s->dali_pct <= 100);
    CHECK(s->strip_pct <= 100);
    CHECK(strlen(s->name) > 0 && strlen(s->name) <= 12);
    for (const char *c = s->name; *c; c++) {
      CHECK(*c >= 'A' && *c <= 'z'); /* samo slova: sigurno za JSON i MQTT */
    }
    for (int j = i + 1; j < SCENE_COUNT; j++) {
      CHECK(strcmp(s->name, scene_get(j)->name) != 0);
    }
  }
}

int main(void) {
  test_find();
  test_get();
  test_table_sane();
  return MT_RESULT();
}
