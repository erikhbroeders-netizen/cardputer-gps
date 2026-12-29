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

- `gps.c`: compileerbare ncurses-basis met een gecentreerd `box()`-venster,
  kleuren, Nederlandse labels en afsluiten met q/ESC.
- `Makefile`: standaard `gcc -Wall -Wextra -O2`, linken met `-lncurses -lm`.
- `adb-build.sh`: pusht `gps.c` en `Makefile` naar
  `/home/rogier/Cardputer/C/gps` en bouwt daar als gebruiker `rogier`.
- `adb-run.sh`: start remote via `adb shell -t`, standaard op 40×17.
- `reference/gps-uconsole.c`: kopie van `/home/erik/C/gps/gps.c`, alleen als
  referentie; niet standaard gebouwd.

De GPS-acquisitie is **nog niet geïmplementeerd**. `gps_source_poll()` is een
lege stub en het scherm toont bewust geen verzonnen positie.

## Geverifieerde omgeving

- Cardputer: Debian 13, aarch64, ADB-serial `CardputerZero-7a6a3f12`.
- GCC 14.2.0, Make 4.4.1, GDB, pkg-config, libc6-dev en libncurses-dev 6.5.
- Een compileer- en linktest met ncurses is geslaagd.
- gpsd, gpspipe, cgps en libgps zijn niet geïnstalleerd.
- `/dev/ttyS0` bestaat, maar is niet als GPS bevestigd. Protocol, baudrate en
  rechten zijn onbekend.
- Beoogd scherm: circa 320×170 pixels; test met een terminal van 40×17.

## Werkwijze en beperkingen

- Reageer in het Nederlands en volg de C/ncurses-stijl in `AGENTS.md`.
- Lees bestanden vóór het wijzigen; wijzig de referentie niet.
- Kies eerst samen met de gebruiker de GPS-bron: serieel, USB, gpsd via het
  netwerk of een duidelijk gelabelde simulatie.
- Installeer geen pakketten, wijzig geen rechten en open geen hardware zonder
  expliciete toestemming.
- Gebruik geen realistisch lijkende coördinaten in een demomodus zonder die
  modus duidelijk te labelen.
- Test met `make clean && make`, `./adb-build.sh` en `./adb-run.sh`.
- Beweer alleen dat GPS werkt na een test met echte data.

## Eerste taak voor de agent

Analyseer de bestaande basis en de referentie. Stel een kort plan voor voor
de GPS-bron en vraag de gebruiker welke hardware/data beschikbaar is. Implementeer
pas daarna de acquisitie, werk de Makefile en documentatie bij en voer de
build- en interactieve tests uit.
