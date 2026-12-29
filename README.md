# Cardputer GPS

Een native C/ncurses-project voor de M5Stack Cardputer Zero. De uConsole is de
ontwikkelmachine; ADB kopieert de bron en start het programma op de Cardputer.

## Huidige staat

`gps.c` draait in **SIMULATIE-modus**: er is onderzoek gedaan naar GPS-
hardware in de Cardputer Zero en die is niet aangetroffen (niets op I2C,
USB of `/dev/ttyS0`; de PL011-UART is bezet door Bluetooth). De
GPS-bron is daarom een duidelijk gelabelde simulatie: `gps_source_poll()`
genereert nep-$GPRMC-regels die door een **echte NMEA-parser**
(`nmea_parse_rmc`, met checksum-controle) gaan. Alle getoonde waarden
zijn nep-data; het scherm meldt dit in geel ("SIMULATIE - geen echte
GPS!").

De parser is herbruikbaar voor een latere echte bron (bijv. een externa
UART-GPS-module op `/dev/ttyS0`). See `AGENTS.md` voor de
hardware-bevindingen en de open beslissingen.

## Bestanden

```text
~/Cardputer/C/gps/
├── gps.c                 # ncurses-UI + NMEA-parser + simulatie
├── test_gps.c            # testharnas voor de parser (make test)
├── Makefile              # lokale build, test en ADB-targets
├── adb-build.sh          # pushen en native bouwen op de Cardputer
├── adb-run.sh            # interactief starten via adb shell -t
├── AGENTS.md             # instructies voor een coding agent
├── VIBE-PROJECT.md       # kant-en-klare brief voor een nieuwe Vibe-sessie
└── reference/
    ├── gps-uconsole.c    # alleen-lezen referentie, niet standaard gebouwd
    └── README.md         # toelichting op de referentie
```

## Snel starten

Vanuit deze map op de uConsole:

```sh
# Optioneel: lokaal compileren en de parser testen
make clean && make
make test

# Native compileren op de Cardputer
./adb-build.sh

# Interactie op de Cardputer via een pseudo-terminal
./adb-run.sh
```

Sluit het programma af met **q** of **ESC**.

De scripts gaan uit van ADB-apparaat `CardputerZero-7a6a3f12` en remote map
`/home/rogier/Cardputer/C/gps`. Ze zetten `TMPDIR` op
`/home/rogier/.cache/tmp` en maken die map indien nodig aan. Andere waarden
kunnen via omgevingsvariabelen worden ingesteld; zie `AGENTS.md`.

## Referentie

`reference/gps-uconsole.c` is een kopie van `/home/erik/C/gps/gps.c`. Die code
gebruikt gpsd/libgps en is nuttig voor de ECEF-conversie, data-verversing en
UI-stijl. Hij is **niet** zonder meer geschikt voor de Cardputer: gpsd en
libgps ontbreken daar en de GPS-hardware is niet bevestigd.

## Volgende stap

Kies samen met de gebruiker een echte GPS-bron (externe UART-module op
`/dev/ttyS0`, gpsd via het netwerk, of iets anders) en sluit die aan op
de bestaande NMEA-parser in `gps_source_poll()`. Werk daarna de
Makefile, documentatie en testprocedure bij.
