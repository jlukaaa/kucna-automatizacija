#!/usr/bin/env bash
# CubeMX pri svakom generisanju prepisuje Makefile. Ova skripta vraca nase putanje:
# zajednicki kod (common/lib) i aplikaciju (App/). Idempotentna je i radi i s CRLF Makefile-om.
# Pokretanje: scripts/patch-makefile.sh firmware/Makefile
# Novi izvorni fajl ili modul se dodaje u liste ispod.
set -euo pipefail
mf="${1:?putanja do Makefile-a, npr. firmware/Makefile}"

srcs=(
  '../common/lib/sensor_math.c'
  '../common/lib/dali_frame.c'
  '../common/lib/hex_util.c'
  '../common/lib/pwm_util.c'
  '../common/lib/zb_frame.c'
  '../common/lib/amr_current.c'
  '../common/lib/rs485_frame.c'
  '../common/lib/tft_ui.c'
  '../common/lib/thermostat.c'
  '../common/lib/scene.c'
  '../common/lib/touch_cal.c'
  '../common/lib/touch_flow.c'
  'App/app.c'
  'App/core/mqtt_app.c'
  'App/core/phy_recover.c'
  'App/comfort/comfort.c'
  'App/comfort/climate.c'
  'App/comfort/ambient.c'
  'App/comfort/dali.c'
  'App/comfort/zigbee.c'
  'App/comfort/fan.c'
  'App/comfort/tft.c'
  'App/comfort/heater.c'
  'App/comfort/strip.c'
  'App/comfort/touch.c'
  'App/energy/energy.c'
)
incs=(
  '-I../common/lib'
  '-IApp'
  '-IApp/core'
  '-IApp/comfort'
  '-IApp/energy'
)

src_block=''
for s in "${srcs[@]}"; do src_block+="$s \\"$'\n'; done
inc_block=''
for i in "${incs[@]}"; do inc_block+="$i \\"$'\n'; done

drop=()
for s in "${srcs[@]}"; do drop+=(-e "$s \\"); done
for i in "${incs[@]}"; do drop+=(-e "$i \\"); done

tmp="$(mktemp)"
sed -i 's/\r$//' "$mf"
# Blokovi idu kroz okruzenje (ENVIRON), ne kroz awk -v: gawk (Git Bash na Windowsu) u -v
# vrijednosti tumaci "\<novi red>" kao nastavak reda i spoji sve fajlove u jedan red.
PATCH_SRC="$src_block" PATCH_INC="$inc_block" awk '
  { print }
  /^C_SOURCES = *\\$/  && !seen_src { printf "%s", ENVIRON["PATCH_SRC"]; seen_src = 1 }
  /^C_INCLUDES = *\\$/ && !seen_inc { printf "%s", ENVIRON["PATCH_INC"]; seen_inc = 1 }
' <(grep -vxF "${drop[@]}" "$mf") > "$tmp"
cat "$tmp" > "$mf"
rm -f "$tmp"

for s in "${srcs[@]}" "${incs[@]}"; do
  grep -qxF -- "$s \\" "$mf" || { echo "GRESKA: $s nije u $mf" >&2; exit 1; }
done
echo "OK: $mf zakrpljen"
