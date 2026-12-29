#!/bin/sh
# Kopieer de C-bron naar de Cardputer en bouw daar native, via SSH over
# WiFi.  Gebruik dit in Host-mode (schuifschakelaar); in Slave-mode zijn
# adb-build.sh en adb-run.sh de juiste scripts.
set -eu

LOCAL_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SSH=${SSH:-ssh}
SCP=${SCP:-scp}
HOST=${CARDPUTER_SSH_HOST:-rogier@192.168.129.58}
REMOTE_DIR=${CARDPUTER_REMOTE_DIR:-/home/rogier/Cardputer/C/gps}
REMOTE_TMP=${CARDPUTER_REMOTE_TMP:-/home/rogier/.cache/tmp}

"$SSH" -o BatchMode=yes "$HOST" "mkdir -p '$REMOTE_DIR' '$REMOTE_TMP'"
"$SCP" -o BatchMode=yes "$LOCAL_DIR/gps.c" "$LOCAL_DIR/Makefile" \
    "$LOCAL_DIR/test_gps.c" "$HOST:$REMOTE_DIR/"
"$SSH" -o BatchMode=yes "$HOST" \
    "env TMPDIR='$REMOTE_TMP' make -C '$REMOTE_DIR' clean && env TMPDIR='$REMOTE_TMP' make -C '$REMOTE_DIR' all"

printf 'Gebouwd op de Cardputer: %s/gps\n' "$REMOTE_DIR"
