# Opdrachtbrief voor een nieuwe Vibe Code-sessie

Deze tekst is bedoeld om te plakken wanneer een nieuw Vibe Code-project voor
de Cardputer GPS wordt gestart. Lees in de sessie eerst `AGENTS.md`,
`README.md`, `gps.c` en `reference/README.md`.

## Opdracht

Werk in `/home/erik/Cardputer/C/gps` op de uConsole. Bouw een native C-
programma `gps.c` voor de M5Stack Cardputer Zero, met een compacte Nederlandse
ncurses-interface. Gebruik ADB om de bron naar de Cardputer te kopiëren, daar
te compileren en het programma interactief te testen.

## Wat al klaarstaat

- `gps.c`: ncurses-venster met een gecentreerd `box()`-kader, kleuren,
  Nederlandse labels, afsluiten met q/ESC, een **echte NMEA-RMC-parser**
  (checksum-controle) en een duidelijk als SIMULATIE gelabelde
  GPS-bron die nep-$GPRMC-regels genereert.
- `test_gps.c`: testharnas voor de parser (`make test`).
- `Makefile`: standaard `gcc -Wall -Wextra -O2`, linken met `-lncurses -lm`,
  plus een `test`-target.
- `adb-build.sh`: pusht `gps.c` en `Makefile` naar
  `/home/rogier/Cardputer/C/gps` en bouwt daar als gebruiker `rogier`.
- `adb-run.sh`: start remote via `adb shell -t`, standaard op 45×10.
- `reference/gps-uconsole.c`: kopie van `/home/erik/C/gps/gps.c`, alleen als
  referentie; niet standaard gebouwd.

Onderzoek wees uit dat de Cardputer Zero **geen GPS-module** heeft
(niets op I2C/USB/ttyS0; PL011 bezet door Bluetooth). De simulatie is
dan ook de bewust gekozen tussenstap; een echte bron moet nog worden
gekozen.

## Geverifieerde omgeving

- Cardputer: Debian 13, aarch64, ADB-serial `CardputerZero-7a6a3f12`.
- GCC 14.2.0, Make 4.4.1, GDB, pkg-config, libc6-dev en libncurses-dev 6.5.
- Een compileer- en linktest met ncurses is geslaagd.
- gpsd, gpspipe, cgps en libgps zijn niet geïnstalleerd.
- `/dev/ttyS0` is de mini-UART (GPIO14/15); onderzoek wees uit dat er niets
  aan hangs (stil op alle gangbare GPS-baudrates). PL011 is bezet door
  Bluetooth.
- Beoogd scherm: circa 320×170 pixels; de terminal is 45×10 tekens
  (`stty size`: "10 45"), het venster is 44×10.

## Werkwijze en beperkingen

- Reageer in het Nederlands en volg de C/ncurses-stijl in `AGENTS.md`.
- Lees bestanden vóór het wijzigen; wijzig de referentie niet.
- Kies samen met de gebruiker een echte GPS-bron (de simulatie is de
  huidige tussenstap): serieel op /dev/ttyS0, gpsd via het netwerk of iets
  anders.
- Installeer geen pakketten, wijzig geen rechten en open geen hardware zonder
  expliciete toestemming.
- Gebruik geen realistisch lijkende coördinaten in een demomodus zonder die
  modus duidelijk te labelen.
- Test met `make clean && make`, `./adb-build.sh` en `./adb-run.sh`.
- Beweer alleen dat GPS werkt na een test met echte data.

## Eerste taak voor de agent

Analyseer de bestaande code (UI + NMEA-parser + simulatie) en de referentie.
Bespreek met de gebruiker welke echte GPS-bron er komt (hardware op
/dev/ttyS0, gpsd via het netwerk, of iets anders). Sluit die daarna aan op
de bestaande parser in `gps_source_poll()`, werk de Makefile en
documentatie bij en voer de build- en interactieve tests uit
(`make clean && make`, `make test`, `./adb-build.sh`, `./adb-run.sh`).
