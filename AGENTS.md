# GPS voor de Cardputer — instructies voor Vibe Code

## Doel en huidige staat

Bouw een native C-programma `gps.c` dat op de Cardputer Zero draait en GPS-
gegevens over het volledige scherm toont, in de huisstijl van ../huisstijl.

**Huidige staat: ECHTE GPS werkt.** De GPS-bron is een u-blox M8
(UBX-M8030, firmware SPG 3.01) aan de USB-A poort van de Cardputer.
Onderzoek (29-12-2026) wees eerder uit dat er geen ingebouwde GPS in de
Cardputer Zero zit: niets op I2C (wel es8390 audio, rx8130 RTC, tca8418
toetsenbord, m5ioe1 IO-expander, bq27220 fuel gauge, bmi270 IMU, imx219
camera), en `/dev/ttyS0` is stil op alle gangbare GPS-baudrates. De
PL011-UART (ttyAMA1) is bezet door Bluetooth; de Grove-poort is alleen
GPIO4 + 5V.

`gps_source_poll()` leest nu niet-blokkeerend van `/dev/ttyACM0`,
verzamelt complete NMEA-regels en voert die aan de **echte NMEA-parser**
(`nmea_parse_rmc`, met checksum-controle). Getest met een echte fix
(50,948937 NB / 4,751006 OL op 29-12-2026, 1 Hz). Het programma meldt in
het Nederlands: geen fix (status V), verouderde data (>5 s zonder RMC) en
een ontbrekende of verloren poort (met herverbindpoging elke 2 s).

Simulatie is behouden als `./gps sim` (duidelijk in geel gelabeld); een
ander apparaatpad kan als argument worden meegegeven. `test_gps.c` test
de parser inclusief een echte opgevangen M8-regel (`make test`).

**Let op bij het openen van de poort:** de M8 reset dan even (boot-
teksten `$GNTXT...`, soms een korte USB-herenumeratie met een
tijdelijke "GPS-poort verloren"-melding); na enkele seconden is de data
er weer dankzij hot-start. Dit is normaal gedrag.

`reference/gps-uconsole.c` is een kopie van `/home/erik/C/gps/gps.c`. Dit is
alleen een referentie en wordt niet door de Makefile gebouwd. Het origineel
gebruikt `gpsd` op `localhost:2947`, `libgps`, ECEF-naar-geodetische conversie
en een ncurses-interface. De oorspronkelijke hardware en gpsd-configuratie
horen bij de uConsole; ze zijn niet bewezen aanwezig op de Cardputer.

## Gecontroleerde Cardputer-omgeving

- Debian 13, `aarch64` (Raspberry Pi Compute Module 0 aan boord).
- GCC/cc 14.2.0, Make 4.4.1, GDB en pkg-config zijn aanwezig.
- `libc6-dev` en `libncurses-dev 6.5` zijn geïnstalleerd.
- `gpsd`, `gpspipe`, `cgps`, `libgps-dev` en `libgps30` zijn **niet**
  geïnstalleerd.
- GPS-ontvanger: u-blox M8 aan USB-A, zichtbaar als
  `ID 1546:01a8 U-Blox AG [u-blox 8]` en `/dev/ttyACM0` (cdc_acm),
  alleen in **Host-mode** van de schuifschakelaar. NMEA op 1 Hz;
  ondersteunt GPS/GLO/GAL/BDS + SBAS/QZSS; `ANTSTATUS=OK`.
- De USB-A poort en USB-C2 delen één dwc2-controller (`otg`): in
  Slave-mode werkt ADB naar de uConsole, in Host-mode werkt de USB-A
  poort als host (o.a. de M8 en een interne USB-LAN-adapter eth0).
- `/dev/ttyS0` is de mini-UART (GPIO14/15, `enable_uart=1`), zonder getty;
  er hangt niets aan. De PL011-UART is in gebruik door Bluetooth.
- WiFi is up (`wlan0`, momenteel 192.168.129.58/23) en `sshd` draait;
  SSH-sleutelauthenticatie vanaf de uConsole is ingesteld voor `rogier`.
- Het beoogde scherm is circa 320×170 pixels. Test de interface via een
  terminal van 45×10 tekens (`stty size` geeft "10 45"); het programma
  vult het volledige scherm in de huisstijl van ../huisstijl (ASCII-kader,
  titel en q/ESC-hint als uitsparing in de randen).

## Build- en testworkflow

Projectmap op de uConsole:

```text
/home/erik/Cardputer/C/gps
```

Lokaal bouwen en de parser testen:

```sh
make clean && make
make test
```

Native bouwen op de Cardputer — **Host-mode** (aanbevolen, GPS werkt dan):

```sh
./ssh-build.sh
./ssh-run.sh          # eventueel: ./ssh-run.sh sim
```

**Slave-mode** (ADB werkt, GPS niet):

```sh
./adb-build.sh
./adb-run.sh
```

De SSH-scripts gebruiken standaard `rogier@192.168.129.58`, remote map
`/home/rogier/Cardputer/C/gps`, remote TMPDIR `/home/rogier/.cache/tmp`
en terminal 45×10 met `TERM=xterm-256color`. Overschrijf desgewenst met
`CARDPUTER_SSH_HOST`, `CARDPUTER_REMOTE_DIR`, `CARDPUTER_REMOTE_TMP`,
`CARDPUTER_ROWS`, `CARDPUTER_COLS`, `SSH` en `SCP`. De ADB-scripts
gebruiken `CARDPUTER_DEVICE` (standaard `CardputerZero-7a6a3f12`) en `ADB`.
`ssh-build.sh` pusht `gps.c`, `Makefile` en `test_gps.c`; breid dit uit
wanneer er extra bronbestanden bij komen.

## Verplichte stijl en grenzen

- Gebruik de C-stijl van `/home/erik/C/gps/gps.c` en de gebruikersvoorkeuren in
  `/home/erik/.vibe/AGENTS.md`.
- Bouw de interface met ncurses over het volledige scherm, in de
  huisstijl van ../huisstijl (zie draw_frame() in gps.c).
- **Uitzondering op box():** de CLI-terminal van de Cardputer kent de
  ACS-kadertekens en de REP-escape niet. Teken het kader met ASCII
  (`+`, `-`, `|`) zoals `draw_frame()` in `gps.c`. Het programma
  selecteert zelf de terminfo-entry `cardputer` via `newterm()` (met
  terugval op `$TERM`), zodat het ongeacht de start-omgeving goed
  rendert; de entry staat in `cardputer.ti` (geïnstalleerd als
  `~rogier/.terminfo/c/cardputer`).
- Gebruik cyaan voor labels, groen voor OK, geel voor waarschuwingen en rood
  voor fouten. Gebruik Nederlandse labels en meldingen.
- Sluit af met **q** en **ESC** en vermeld beide in de onderrand.
- Compileer netjes met `gcc -Wall -Wextra -O2` en benodigde libraries.
- Lees bestaande bestanden vóór het wijzigen en behoud de referentie en
  ongerelateerde bestanden.
- Installeer geen gpsd/libgps-pakketten, wijzig geen rechten en open geen
  seriële hardware zonder eerst de keuze met de gebruiker te bespreken.
- Beweer nooit dat GPS werkt zonder een echte test met echte data. Een
  simulatie moet duidelijk als simulatie zijn gelabeld.

## Open keuzes en aandachtspunten

1. **Extra NMEA-regels:** de parser verwerkt nu alleen RMC. GGA (fix-
   kwaliteit, satellietaantal, HDOP) en GSV (satellieten in beeld) zijn
   beschikbaar in de datastroom en kunnen desgewenst worden toegevoegd.
2. **UBX-protocol:** de M8 supports ook binair UBX; dat vraagt een andere
   parser maar geeft meer informatie (bijv. navigatie-status).
3. **Reset-bij-openen:** de M8 reset bij het openen van /dev/ttyACM0.
   Overweeg bij vervolgwerk een "even wachten"-melding in plaats van
   meteen een rode poortmelding te tonen.
4. **Data en scherm:** welke extra velden zijn essentieel op 45×10, hoe
   vaak wordt ververst en hoe worden verouderde data getoond?

Begin niet met het klakkeloos overnemen van de uConsole-code: die kan zonder
aanpassingen niet bouwen op de Cardputer en kan de verkeerde hardware
aanspreken.

## Definitie van klaar

- `make clean && make` voltooit zonder waarschuwingen.
- `make test` slaagt (inclusief de echte M8-testregel).
- `./ssh-build.sh` bouwt native als `rogier` op de Cardputer.
- `./ssh-run.sh` start interactief en q/ESC sluiten netjes af.
- De GPS-bron is getest met echte data (gedaan: fix op 29-12-2026).
- Verouderde/ongeldige data en ontbrekende hardware geven een Nederlandse
  fout- of waarschuwingsmelding.
- README en projectdocumentatie zijn bijgewerkt met de gemaakte keuzes.
