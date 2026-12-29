# Cardputer GPS

Een native C/ncurses-project voor de M5Stack Cardputer Zero. De uConsole is de
ontwikkelmachine; ADB kopieert de bron en start het programma op de Cardputer.

## Huidige staat

`gps.c` is een **compileerbare basis**, nog geen complete GPS-ontvanger. Het
programma toont een compact venster met status, coördinaten, datum/tijd en fix.
Zolang er geen GPS-bron is gekoppeld, blijven de waarden opzettelijk leeg.

De eigenlijke GPS-implementatie moet nog worden gekozen. Zie `AGENTS.md` voor
de gecontroleerde hardwarefeiten en de open beslissingen.

## Bestanden

```text
~/Cardputer/C/gps/
├── gps.c                 # compileerbare ncurses-projectbasis
├── Makefile              # lokale build en ADB-targets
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
# Optioneel: lokaal compileren
make clean && make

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

Kies samen met de gebruiker de GPS-bron voordat je `gps_source_poll()`
implementeert. Werk daarna de Makefile, documentatie en testprocedure bij.
