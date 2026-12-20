MC Server (Android 4.4.2+, ARM 32-bit) - serwer Paper 1.12.2 + wbudowana Java 8

BUDOWA: wrzuc CALA zawartosc tego folderu do glownego katalogu repo na GitHubie (bez zipa!).
GitHub Actions (.github/workflows/build.yml) sam pobierze JRE + Paper 1.12.2-1620 i zbuduje APK -> zakladka Actions -> Artifacts -> MCServer-apk.
Recznie: bash get-jre.sh (pobierze JRE i Paper do assets/), potem Android Studio -> Build APK.
Jesli aplikacja sie wywali: ekran bledu pokazuje trace, zapis tez w /sdcard/MCServer/crash.txt.
APK ma ok. 80 MB - w srodku jest JRE 8 + Paper 1.12.2-1620 (OpenJDK 8 pod Androida API 19, z Google61/PojavLauncher-android4,
licencja GPLv2+Classpath Exception, pliki LICENSE w tym folderze).

x86 (np. Lenovo Yoga Tablet 2 z Intel Atom, Android 4.4): get-jre-x86.sh bierze JRE 8 x86 z PojavLaunchera i dokleja
api19-x86/libapi19.so (nasze shimy funkcji libc z API 21). Aplikacja sama wybiera JRE wg ABI urzadzenia.
Reczny wariant: wrzuc jre8-x86.tar.gz do /sdcard/MCServer/ i kliknij Instaluj.

UZYCIE:
 1. Zainstaluj APK, uruchom, kliknij "Instaluj":
    - rozpakuje wbudowane JRE (ok. 100 MB w pamieci wewnetrznej, 1-3 min),
    - skopiuje wbudowany Paper 1.12.2-1620 (paper.jar) z APK - albo wezmie server.jar/paper.jar z /sdcard/MCServer/.
 2. "Start". IP serwera widac u gory ekranu, port 25565.
 3. RAM: pole "RAM (MB)" - na starych telefonach zostaw 256-384.
Potrzebujesz min. ok. 250 MB wolnego miejsca w pamieci wewnetrznej.
