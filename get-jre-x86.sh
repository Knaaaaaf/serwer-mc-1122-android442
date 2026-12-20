#!/bin/bash
# Buduje JRE 8 dla x86 + Android 4.4 i zapisuje jako app/src/main/assets/jre8-x86.tar.gz
# Zrodlo: JRE x86 z PojavLaunchera v3.3.1 (OpenJDK 8, GPLv2+CPE, zbudowane pod API 21)
# + nasza biblioteka zgodnosci api19-x86/libapi19.so (funkcje libc z API 21, brakujace w Androidzie 4.4)
set -e
cd "$(dirname "$0")"
ROOT=$(pwd)
W=$(mktemp -d)

bash api19-x86/build-x86.sh
curl -fL --retry 3 --retry-delay 5 -o "$W/pojav.apk" \
  https://github.com/PojavLauncherTeam/PojavLauncher/releases/download/v3.3.1-release/app-debug.apk
unzip -q "$W/pojav.apk" assets/components/jre/bin-x86.tar.xz assets/components/jre/universal.tar.xz -d "$W"
mkdir "$W/jre"
tar xJf "$W/assets/components/jre/universal.tar.xz" -C "$W/jre"
tar xJf "$W/assets/components/jre/bin-x86.tar.xz" -C "$W/jre"
cd "$W/jre"

# odchudzenie
rm -rf man lib/images lib/fonts lib/jfr lib/jfr.jar lib/applet lib/jvm.hprof.txt lib/jexec
find . -name "*.diz" -delete
cd lib/i386
rm -f libawt_xawt.so libjawt.so libj2pcsc.so libj2gss.so libhprof.so libjdwp.so libdt_socket.so libjsdt.so libjava_crw_demo.so libattach.so
mv libfreetype.so.6 libfreetype.so
rm -f server/libjsig.so; cp libjsig.so server/libjsig.so   # symlink -> zwykly plik
cp "$ROOT/api19-x86/libapi19.so" libapi19.so
cd ../..

# dopisz libapi19.so jako zaleznosc kazdej biblioteki, ktora uzywa naszych symboli
SHIM=$(readelf --dyn-syms -W lib/i386/libapi19.so | awk '$7!="UND" && $8!="" && $8!="Name"{print $8}' | sort -u)
for f in $(find lib bin -type f \( -name "*.so" -o -path "bin/*" \)); do
  [ "$(basename "$f")" = "libapi19.so" ] && continue
  und=$(readelf --dyn-syms -W "$f" 2>/dev/null | awk '$7=="UND"{print $8}' | sed 's/@.*//' | sort -u)
  if [ -n "$(comm -12 <(echo "$SHIM") <(echo "$und"))" ]; then patchelf --add-needed libapi19.so "$f"; echo "NEEDED+ $f"; fi
done

# kontrola kompletnosci
for f in bin/java lib/i386/jli/libjli.so lib/i386/server/libjvm.so lib/i386/libjava.so lib/rt.jar lib/i386/libapi19.so lib/i386/jvm.cfg; do
  [ -f "$f" ] || { echo "BRAK $f w JRE x86!"; exit 1; }
done
[ -z "$(find . -type l)" ] || { echo "UWAGA: sa dowiazania symboliczne"; find . -type l; exit 1; }

cd "$ROOT"
mkdir -p app/src/main/assets
tar --owner=0 --group=0 -C "$W/jre" -cf - . | gzip -9 > app/src/main/assets/jre8-x86.tar.gz
ls -la app/src/main/assets/jre8-x86.tar.gz
rm -rf "$W"
