#!/bin/bash
# Pobiera JRE 8 (OpenJDK 8 pod Android 4.4, ARM32) z releasu Google61/PojavLauncher-android4,
# odchudza je i zapisuje jako app/src/main/assets/jre8-arm.tar.gz
set -e
cd "$(dirname "$0")"
W=$(mktemp -d)
curl -fL --retry 3 --retry-delay 5 -o "$W/full.apk" https://github.com/Google61/PojavLauncher-android4/releases/download/ics_old/app-debug.apk
unzip -q "$W/full.apk" assets/components/jre/bin-arm.tar.xz -d "$W"
mkdir "$W/jre"
tar xJf "$W/assets/components/jre/bin-arm.tar.xz" -C "$W/jre"
cd "$W/jre"
rm -rf man lib/images lib/fonts lib/jfr lib/jfr.jar lib/applet lib/jvm.hprof.txt
# symlink -> zwykly plik (nasz rozpakowywacz tar pomija dowiazania symboliczne)
rm -f lib/aarch32/client/libjsig.so; cp lib/aarch32/libjsig.so lib/aarch32/client/libjsig.so
# sprawdzenie, ze JRE jest kompletne
for f in bin/java lib/aarch32/jli/libjli.so lib/aarch32/client/libjvm.so lib/aarch32/libjava.so lib/rt.jar; do
  [ -f "$f" ] || { echo "BRAK $f w JRE!"; exit 1; }
done
find . -type l | while read l; do echo "UWAGA: dowiazanie $l"; done
cd - >/dev/null
mkdir -p app/src/main/assets
tar --owner=0 --group=0 -C "$W/jre" -cf - . | gzip -9 > app/src/main/assets/jre8-arm.tar.gz
ls -la app/src/main/assets/jre8-arm.tar.gz
# Paper 1.12.2-1620 w APK (wbudowany, bez pobierania na telefonie)
curl -fL --retry 3 --retry-delay 5 -o app/src/main/assets/paper.jar \
  "https://fill-data.papermc.io/v1/objects/3a2041807f492dcdc34ebb324a287414946e3e05ec3df6fd03f5b5f7d9afc210/paper-1.12.2-1620.jar"
echo "3a2041807f492dcdc34ebb324a287414946e3e05ec3df6fd03f5b5f7d9afc210  app/src/main/assets/paper.jar" | sha256sum -c -
# usun stary server.jar jesli zostal
rm -f app/src/main/assets/server.jar
ls -la app/src/main/assets
rm -rf "$W"
