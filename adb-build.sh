#!/bin/sh
# Kopieer de C-bron naar de Cardputer en bouw daar native.
set -eu

LOCAL_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ADB=${ADB:-adb}
DEVICE=${CARDPUTER_DEVICE:-CardputerZero-7a6a3f12}
REMOTE_DIR=${CARDPUTER_REMOTE_DIR:-/home/rogier/Cardputer/C/gps}
REMOTE_TMP=${CARDPUTER_REMOTE_TMP:-/home/rogier/.cache/tmp}

"$ADB" -s "$DEVICE" shell "runuser -u rogier -- mkdir -p '$REMOTE_DIR' '$REMOTE_TMP'"
"$ADB" -s "$DEVICE" push "$LOCAL_DIR/gps.c" "$REMOTE_DIR/gps.c"
"$ADB" -s "$DEVICE" push "$LOCAL_DIR/Makefile" "$REMOTE_DIR/Makefile"
"$ADB" -s "$DEVICE" shell "chown -R rogier:rogier '$REMOTE_DIR' && chown rogier:rogier '$REMOTE_TMP' && runuser -u rogier -- env TMPDIR='$REMOTE_TMP' make -C '$REMOTE_DIR' clean && runuser -u rogier -- env TMPDIR='$REMOTE_TMP' make -C '$REMOTE_DIR' all"

printf 'Gebouwd op de Cardputer: %s/gps\n' "$REMOTE_DIR"
