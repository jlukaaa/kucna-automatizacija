/* Discovery za izbor scene u Home Assistantu (select). Imena u "options" su ista kao u common/lib/scene.c.
 * Topic + payload mora stati u 240 B, vidi docs/mqtt-contract.md. */
#ifndef COMFORT_SCENE_CFG_H
#define COMFORT_SCENE_CFG_H

#define CFG_SCENE "{\"name\":\"Scena\",\"uniq_id\":\"komfor_scene\",\"cmd_t\":\"komfor/scene/set\"," \
                  "\"stat_t\":\"komfor/scene\",\"options\":[\"Dan\",\"Vecer\",\"Film\",\"Noc\",\"Odsutan\"]," \
                  "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

#endif /* COMFORT_SCENE_CFG_H */
