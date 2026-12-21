#!/usr/bin/env bash
# Resumo compacto da stack de um projeto Android. Somente leitura.
set -uo pipefail
root="${1:-.}"
cd "$root" 2>/dev/null || { echo "error: pasta inacessível"; exit 1; }

files() { find . -maxdepth 6 \( -name build -o -name .gradle -o -name .git -o -name node_modules \) -prune -o -type f "$@" -print 2>/dev/null; }
gradle=$(files \( -name 'build.gradle' -o -name 'build.gradle.kts' -o -name 'settings.gradle*' -o -name '*.versions.toml' -o -name '*.gradle.kts' \) | sort -u)
[ -n "$gradle" ] || { echo "project: none"; exit 0; }

scan() { printf '%s\n' "$gradle" | tr '\n' '\0' | xargs -0 grep -hsE "$@" | grep -vE '^[[:space:]]*(//|#)'; }
join() { sort -u | paste -sd, - | sed 's/,/, /g'; }

echo "project: android"
echo "modules: $(printf '%s\n' "$gradle" | grep -E '/build\.gradle(\.kts)?$' | sed -E 's#^\./##; s#/?build\.gradle(\.kts)?$##; s#^$#root#' | join)"
for k in minSdk targetSdk compileSdk ndkVersion; do
  v=$(scan -i "(^|[^A-Za-z])${k}(Version)?[\"' ]*[ =(]" | grep -oiE "${k}.*" | sed -E 's/^[A-Za-z]+[[:space:]]*=?[[:space:]]*//; s/[[:space:]]+$//' | join)
  [ -n "$v" ] && echo "$k: $v"
done
v=$(scan '^[[:space:]]*(kotlin|agp|ksp|room|hilt|ktor|retrofit|compose-?bom|composeBom|androidGradlePlugin)[A-Za-z-]*[[:space:]]*=[[:space:]]*"' | sed -E 's/^[[:space:]]+//; s/[[:space:]]+//g' | join)
[ -n "$v" ] && echo "versions: $v"

libs=""
while IFS='|' read -r name re; do
  scan -i "$re" | grep -q . && libs="$libs $name"
done <<'L'
compose|androidx\.compose|compose-bom|compose[[:space:]]*=[[:space:]]*true
room|androidx\.room
sqldelight|sqldelight
hilt|hilt
koin|io\.insert-koin|koin-
ktor|io\.ktor
retrofit|com\.squareup\.retrofit2|retrofit
workmanager|androidx\.work
paging|androidx\.paging
kapt|kapt
ksp|com\.google\.devtools\.ksp|plugins\.ksp|ksp\(
ndk|externalNativeBuild|ndkVersion
L
echo "libs:${libs:- none}"
abi=$(scan 'abiFilters' | grep -oE 'arm64-v8a|armeabi-v7a|x86_64|x86' | join); [ -n "$abi" ] && echo "abi: $abi"
echo "manifests: $(files -name AndroidManifest.xml | sed 's#^\./##' | join)"
[ -n "$(files -path '*/schemas/*' -name '*.json')" ] && echo "room_schemas: yes"
exit 0
