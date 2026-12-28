#include "scene.h"

#include <string.h>

/* Imena moraju biti ista kao u "options" u CFG_SCENE (firmware/App/comfort/scene_cfg.h), provjerava test. */
static const scene_t scenes[SCENE_COUNT] = {
    {"Dan", 28000, 100, 100},
    {"Vecer", 30000, 40, 40},
    {"Film", 28000, 0, 15},
    {"Noc", 26000, 0, 5},
    {"Odsutan", 25000, 0, 0},
};

const scene_t *scene_get(int idx) {
  if (idx < 0 || idx >= SCENE_COUNT) {
    return NULL;
  }
  return &scenes[idx];
}

int scene_find(const uint8_t *text, uint16_t len) {
  for (int i = 0; i < SCENE_COUNT; i++) {
    if (strlen(scenes[i].name) == len && memcmp(scenes[i].name, text, len) == 0) {
      return i;
    }
  }
  return -1;
}
