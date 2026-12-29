# GPS voor de Cardputer — instructies voor Vibe Code

## Doel en huidige staat

Bouw een native C-programma `gps.c` dat op de Cardputer Zero draait en GPS-
gegevens in een compact ncurses-venster toont.

**Huidige staat: SIMULATIE-modus.** Onderzoek (29-12-2026) wees uit dat er
geen GPS-module in de Cardputer Zero zit: niets op I2C (wel es8390 audio,
rx8130 RTC, tca8418 toetsenbord, m5ioe1 IO-expander, bq27220 fuel gauge,
bmi270 IMU, imx219 camera), niets op USB, en `/dev/ttyS0` is stil op alle
gangbare GPS-baudrates (4800 t/m 115200). De PL011-UART (ttyAMA1) is bezet
door Bluetooth; de Grove-poort is alleen GPIO4 + 5V. De Cardputer-klok loopt
bovendien een jaar vooruit (RTC staat op 2026).

Daarom genereert `gps_source_poll()` nu nep-$GPRMC-regels (max. 1/sec,
positie in een cirkeltje) die door een **echte NMEA-parser**
(`nmea_parse_rmc`, met checksum-controle) gaan. Het scherm labelt dit
overal in geel als SIMULATIE. `test_gps.c` test de parser (make test).
Er zijn geen GPS-coordinaten verzonnen buiten deze gelabelde simulatie.

`reference/gps-uconsole.c` is een kopie van `/home/erik/C/gps/gps.c`. Dit is
alleen een referentie en wordt niet door de Makefile gebouwd. Het origineel
gebruikt `gpsd` op `localhost:2947`, `libgps`, ECEF-naar-geodetische conversie
en een ncurses-interface. De oorspronkelijke hardware en gpsd-configuratie
horen bij de uConsole; ze zijn niet bewezen aanwezig op de Cardputer.

## Gecontroleerde Cardputer-omgeving

- Debian 13, `aarch64`.
- GCC/cc 14.2.0, Make 4.4.1, GDB en pkg-config zijn aanwezig.
- `libc6-dev` en `libncurses-dev 6.5` zijn geïnstalleerd.
- Een compileer- en linktest met `-Wall -Wextra -O2 -lncurses` is geslaagd.
- `gpsd`, `gpspipe`, `cgps`, `libgps-dev` en `libgps30` zijn **niet**
  geïnstalleerd.
- `/dev/ttyS0` is de mini-UART (GPIO14/15, `enable_uart=1`), zonder getty;
  onderzoek wees uit dat er niets aan hangt (stil op alle gangbare
  GPS-baudrates). De PL011-UART is in gebruik door Bluetooth.
- Het beoogde scherm is circa 320×170 pixels. Test de interface via een
  terminal van 40×17 tekens; de huidige basis gebruikt een venster van 40×15.

## Build- en testworkflow

Projectmap op de uConsole:

```text
/home/erik/Cardputer/C/gps
```

Lokaal bouwen, wanneer de lokale ncurses-ontwikkelbestanden aanwezig zijn:

```sh
make clean && make
```

Native bouwen op de Cardputer:

```sh
./adb-build.sh
```

Interactief starten:

```sh
./adb-run.sh
```

De scripts gebruiken standaard:

- ADB-apparaat `CardputerZero-7a6a3f12`;
- remote map `/home/rogier/Cardputer/C/gps`;
- remote gebruiker `rogier`;
- remote TMPDIR `/home/rogier/.cache/tmp`; de scripts maken die map automatisch aan;
- terminal 40×17 en `TERM=xterm-256color`.

Overschrijf deze standaardwaarden indien nodig met `CARDPUTER_DEVICE`,
`CARDPUTER_REMOTE_DIR`, `CARDPUTER_REMOTE_TMP`, `CARDPUTER_ROWS`,
`CARDPUTER_COLS` en `ADB`. `adb-build.sh` pusht momenteel `gps.c` en
`Makefile`; breid dat script en de Makefile uit wanneer er extra bronbestanden
bij komen.

## Verplichte stijl en grenzen

- Gebruik de C-stijl van `/home/erik/C/gps/gps.c` en de gebruikersvoorkeuren in
  `/home/erik/.vibe/AGENTS.md`.
- Bouw de interface met ncurses, `box()` en een gecentreerd venster.
- Gebruik cyaan voor labels, groen voor OK, geel voor waarschuwingen en rood
  voor fouten. Gebruik Nederlandse labels en meldingen.
- Sluit af met **q** en **ESC** en vermeld beide onderin het venster.
- Compileer netjes met `gcc -Wall -Wextra -O2` en benodigde libraries.
- Lees bestaande bestanden vóór het wijzigen en behoud de referentie en
  ongerelateerde bestanden.
- Installeer geen gpsd/libgps-pakketten, wijzig geen rechten en open geen
  seriële hardware zonder eerst de keuze met de gebruiker te bespreken.
- Beweer nooit dat GPS werkt zonder een echte test met echte data. Een
  simulatie moet duidelijk als simulatie zijn gelabeld.

## Keuzes die eerst opgelost moeten worden

1. **GPS-bron:** voor nu is een duidelijk gelabelde **simulatie** gekozen
   (geimplementeerd). Voor een echte bron zijn de opties: externe
   UART-GPS-module op `/dev/ttyS0` (GPIO14/15; eerst nagaan of die pinnen
   op de PCB naar buiten zijn gebracht), gpsd op de uConsole via het
   netwerk, of een USB-ontvanger (lastig: USB wordt door ADB/dwc2 gebruikt).
2. **Protocol:** de parser verwerkt nu NMEA-RMC; bij serieel ook baudrate
   en toegangsrechten voor `rogier` vaststellen. UBX of gpsd-JSON vraagt
   een andere parser.
3. **Afhankelijkheden:** als voor `libgps` wordt gekozen, zijn expliciet
   toestemming voor installatie en een aangepaste `LDLIBS` met `-lgps` nodig.
4. **Data en scherm:** welke velden zijn essentieel op 40×17, hoe vaak wordt
   ververst en hoe worden verouderde of ongeldige data getoond?

Begin niet met het klakkeloos overnemen van de uConsole-code: die kan zonder
aanpassingen niet bouwen op de Cardputer en kan de verkeerde hardware
aanspreken.

## Definitie van klaar

- `make clean && make` voltooit zonder waarschuwingen.
- `./adb-build.sh` bouwt native als `rogier` op de Cardputer.
- `./adb-run.sh` start interactief en q/ESC sluiten netjes af.
- De gekozen GPS-bron is getest met echte data, of een simulatie is duidelijk
  als zodanig gelabeld.
- Verouderde/ongeldige data en ontbrekende hardware geven een Nederlandse
  fout- of waarschuwingsmelding.
- README en projectdocumentatie zijn bijgewerkt met de gemaakte keuzes.
