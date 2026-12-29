# Cardputer GPS

Een native C/ncurses-project voor de M5Stack Cardputer Zero met een
u-blox M8 GPS-ontvanger. De uConsole is de ontwikkelmachine; in Host-mode
werkt de verbinding via SSH over WiFi, in Slave-mode via ADB.

## Huidige staat

`gps.c` leest **echte GPS-data** van een u-blox M8 (UBX-M8030) aan de
USB-A poort van de Cardputer. Die poort werkt alleen in **Host-mode**
(schuifschakelaar rechts/omlaag); de ontvanger verschijnt dan als
`/dev/ttyACM0` en stuurt NMEA-regels op 1 Hz. Getest met een echte fix
(50,948937 NB / 4,751006 OL op 29-12-2026).

De NMEA-parser (`nmea_parse_rmc`, met checksum-controle) verwerkt
$--RMC-regels van elke talker. `gps_source_poll()` leest niet-blokkeerend,
verzamelt complete regels en voert die aan de parser. Het programma
gaat om met:

- **geen fix** (status V): geel "Zoekt satellieten...";
- **verouderde data** (geen RMC langer dan 5 s): rode melding;
- **ontbrekende/verloren poort**: rode melding, met automatische
  herverbindpoging elke 2 s.

Let op: bij het openen van de poort reset de M8 even (boot-teksten
`$GNTXT...`); na enkele seconden is de data er weer (hot-start).

Simulatie blijft beschikbaar via `./gps sim` — duidelijk in geel
gelabeld als SIMULATIE. Een ander apparaatpad kan als argument:
`./gps /dev/ttyACM1`.

Zie `AGENTS.md` voor de hardware-bevindingen en de workflow.

## Bestanden

```text
~/Cardputer/C/gps/
├── gps.c                 # ncurses-UI + NMEA-parser + seriele bron + simulatie
├── test_gps.c            # testharnas voor de parser (make test)
├── Makefile              # lokale build en test
├── ssh-build.sh          # pushen en native bouwen via SSH (Host-mode)
├── ssh-run.sh            # interactief starten via SSH (Host-mode)
├── adb-build.sh          # bouwen via ADB (Slave-mode)
├── adb-run.sh            # starten via ADB (Slave-mode)
├── AGENTS.md             # instructies voor een coding agent
├── VIBE-PROJECT.md       # kant-en-klare brief voor een nieuwe Vibe-sessie
└── reference/
    ├── gps-uconsole.c    # alleen-lezen referentie, niet standaard gebouwd
    └── README.md         # toelichting op de referentie
```

## Snel starten

Vanuit deze map op de uConsole (Cardputer in **Host-mode**:)

```sh
# Optioneel: lokaal compileren en de parser testen
make clean && make
make test

# Native compileren op de Cardputer (via SSH over WiFi)
./ssh-build.sh

# Interactie op de Cardputer via SSH met pty
./ssh-run.sh

# Simulatie zonder hardware
./ssh-run.sh sim
```

Sluit het programma af met **q** of **ESC**.

De SSH-scripts gaan uit van `rogier@192.168.129.58` en remote map
`/home/rogier/Cardputer/C/gps`, met TMPDIR `/home/rogier/.cache/tmp` en
een terminal van 45×10. Andere waarden kunnen via omgevingsvariabelen
worden ingesteld (`CARDPUTER_SSH_HOST`, `CARDPUTER_REMOTE_DIR`,
`CARDPUTER_REMOTE_TMP`, `CARDPUTER_ROWS`, `CARDPUTER_COLS`); zie
`AGENTS.md`. SSH-sleutelauthenticatie is eenmalig ingesteld vanaf de
uConsole. In Slave-mode gebruik je `adb-build.sh`/`adb-run.sh`.

## Terminal op de Cardputer (belangrijk)

De ingebouwde CLI-terminal van de Cardputer begrijpt de ncurses
grafische kadertekens (ACS) niet — die verschijnen als letters
`l q k x m j` — en ook de "repeat-teken"-escape (REP) niet, waardoor
lange lijnen verdwalen. Daarom:

- `gps.c` tekent het kader met gewone ASCII (`+`, `-`, `|`) via
  `draw_frame()`, niet met `box()`;
- er is een eigen terminfo-entry **`cardputer`** (afgeleid van
  xterm-256color, mét kleuren maar zonder REP/ACS/ech/ich/dl).
  Geïnstalleerd op de Cardputer als `~rogier/.terminfo/c/cardputer`;
  de bron staat in deze repo als `cardputer.ti`. Opnieuw installeren:
  `tic -x cardputer.ti` als gebruiker `rogier` op de Cardputer;
- `ssh-run.sh` en `adb-run.sh` gebruiken standaard `TERM=cardputer`
  (aanpasbaar via `CARDPUTER_TERM`).

## Referentie

`reference/gps-uconsole.c` is een kopie van `/home/erik/C/gps/gps.c`. Die code
gebruikt gpsd/libgps en is nuttig voor de ECEF-conversie, data-verversing en
UI-stijl. Hij is **niet** zonder meer geschikt voor de Cardputer: gpsd en
libgps ontbreken daar.
