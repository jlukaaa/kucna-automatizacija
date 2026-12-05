#!/usr/bin/env bash
# CubeMX pri svakom generisanju prepisuje Makefile. Ova skripta vraca putanje do
# zajednickog koda (common/lib). Idempotentna je i radi i s CRLF Makefile-om.
# Pokretanje: scripts/patch-makefile.sh comfort/firmware/Makefile
set -euo pipefail
mf="${1:?putanja do Makefile-a, npr. comfort/firmware/Makefile}"
src='../../common/lib/sensor_math.c'
inc='-I../../common/lib'
tmp="$(mktemp)"
sed -i 's/\r$//' "$mf"
awk -v src="$src" -v inc="$inc" '
  { print }
  /^C_SOURCES = *\\$/  && !seen_src { print src " \\"; seen_src = 1 }
  /^C_INCLUDES = *\\$/ && !seen_inc { print inc " \\"; seen_inc = 1 }
' <(grep -vxF -e "$src \\" -e "$inc \\" "$mf") > "$tmp"
cat "$tmp" > "$mf"
rm -f "$tmp"
grep -q -F "$src" "$mf" && grep -q -F -e "$inc" "$mf" && echo "OK: $mf zakrpljen"
