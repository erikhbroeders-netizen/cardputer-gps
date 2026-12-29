# Referentie: uConsole GPS

`gps-uconsole.c` is een ongewijzigde kopie van:

```text
/home/erik/C/gps/gps.c
```

Het bestand is alleen als referentie opgenomen en wordt niet door de
bovenliggende Makefile gebouwd.

## Wat de referentie doet

- Leest gpsd op `localhost:2947` via `libgps`.
- Gebruikt de HackerGadgets AIO V2 GPS-opstelling van de uConsole.
- Leidt latitude/longitude af uit verse ECEF-data in ruwe TPV-JSON.
- Behandelt verouderde data en de bekende dummy-positie 30/120.
- Toont een ncurses-venster met Nederlandse labels en q/ESC om af te sluiten.

## Belangrijk voor de Cardputer

Deze code bewijst niet dat de Cardputer dezelfde GPS-hardware of gpsd heeft.
Op de Cardputer zijn gpsd en libgps niet geïnstalleerd. `/dev/ttyS0` bestaat
wel, maar de functie en het protocol zijn niet bevestigd.

Herbruikbare ideeën zijn de ECEF-conversie, de omgang met verse en verouderde
data en de UI-stijl. Neem niet zonder controle de harde gpsd-host, devicepaden
of library-afhankelijkheden over.
