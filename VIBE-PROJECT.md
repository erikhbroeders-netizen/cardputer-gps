# Opdrachtbrief voor een nieuwe Vibe Code-sessie

Deze tekst is bedoeld om te plakken wanneer een nieuw Vibe Code-project voor
de Cardputer GPS wordt gestart. Lees in de sessie eerst `AGENTS.md`,
`README.md`, `gps.c` en `reference/README.md`.

## Opdracht

Werk in `/home/erik/Cardputer/C/gps` op de uConsole aan het native C-
programma `gps.c` voor de M5Stack Cardputer Zero, met een compacte
Nederlandse ncurses-interface over het volledige scherm in de huisstijl
van ../huisstijl. De Cardputer staat in
**Host-mode**: gebruik `ssh-build.sh` en `ssh-run.sh` (SSH over WiFi) om
te bouwen en interactief te testen. In Slave-mode zijn de ADB-scripts de
juiste keuze, maar dan werkt de GPS niet.

## Wat al klaarstaat

- `gps.c`: volledig-scherm ncurses-interface in de huisstijl van
  ../huisstijl (ASCII-kader, titel en q/ESC-hint in de randen), kleuren,
  Nederlandse labels, afsluiten met q/ESC, een **echte NMEA-RMC-parser**
  (checksum-controle) en een **echte seriële GPS-bron** die
  niet-blokkeerend van `/dev/ttyACM0` leest (u-blox M8 aan USB-A).
  Simulatie blijft beschikbaar via `./gps sim` (geel gelabeld).
- Nederlandse meldingen voor geen fix (status V), verouderde data (>5 s)
  en een ontbrekende/verloren poort (herverbindpoging elke 2 s).
- `test_gps.c`: testharnas voor de parser (`make test`), inclusief een
  echte opgevangen M8-regel.
- `Makefile`: standaard `gcc -Wall -Wextra -O2`, linken met `-lncurses -lm`,
  plus een `test`-target.
- `ssh-build.sh` / `ssh-run.sh`: bouwen en starten via SSH
  (`rogier@192.168.129.58`, standard 45×10); `adb-build.sh` /
  `adb-run.sh`: dezelfde workflow via ADB in Slave-mode.
- `reference/gps-uconsole.c`: kopie van `/home/erik/C/gps/gps.c`, alleen als
  referentie; niet standaard gebouwd.

De GPS werkt met echte data: een u-blox M8 (UBX-M8030) aan de USB-A
poort, getest met een echte fix op 29-12-2026 (50,948937 NB /
4,751006 OL, 1 Hz). Let op: de M8 reset bij het openen van de poort
(boot-teksten, korte herenumeratie); na enkele seconden is de data er
weer (hot-start).

## Geverifieerde omgeving

- Cardputer: Debian 13, aarch64 (CM0), SSH via WiFi als `rogier`
  (sleutelauthenticatie ingesteld); ADB-serial `CardputerZero-7a6a3f12`
  werkt alleen in Slave-mode.
- GCC 14.2.0, Make 4.4.1, GDB, pkg-config, libc6-dev en libncurses-dev 6.5.
- gpsd, gpspipe, cgps en libgps zijn niet geïnstalleerd.
- GPS: u-blox M8 als `/dev/ttyACM0` (cdc_acm, `ID 1546:01a8`), alleen in
  Host-mode; NMEA op 1 Hz, GPS/GLO/GAL/BDS + SBAS/QZSS.
- `/dev/ttyS0` is de mini-UART (GPIO14/15); er hangt niets aan. PL011 is
  bezet door Bluetooth.
- Beoogd scherm: circa 320×170 pixels; de terminal is 45×10 tekens
  (`stty size`: "10 45"); het programma vult het volledige scherm.

## Werkwijze en beperkingen

- Reageer in het Nederlands en volg de C/ncurses-stijl in `AGENTS.md`.
- Lees bestanden vóór het wijzigen; wijzig de referentie niet.
- Installeer geen pakketten, wijzig geen rechten en open geen hardware zonder
  expliciete toestemming.
- Gebruik geen realistisch lijkende coördinaten in een demomodus zonder die
  modus duidelijk te labelen.
- Test met `make clean && make`, `make test`, `./ssh-build.sh` en
  `./ssh-run.sh` (of de ADB-varianten in Slave-mode).
- Beweer alleen dat GPS werkt na een test met echte data.

## Eerste taak voor de agent

Analyseer de bestaande code (UI + NMEA-parser + seriële bron) en de
referentie. Bespreek met de gebruiker welke uitbreiding er komt, bijv.:
GGA/GSV-regels parsen (satellieten, HDOP), UBX-protocol, een nettere
afhandeling van de reset-bij-openen, of extra schermvelden. Werk de
Makefile en documentatie bij en voer de build- en interactieve tests uit
(`make clean && make`, `make test`, `./ssh-build.sh`, `./ssh-run.sh`).
