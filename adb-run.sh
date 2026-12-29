#!/bin/sh
# Start het remote gebouwde programma in een interactieve ADB-terminal.
set -eu

ADB=${ADB:-adb}
DEVICE=${CARDPUTER_DEVICE:-CardputerZero-7a6a3f12}
REMOTE_DIR=${CARDPUTER_REMOTE_DIR:-/home/rogier/Cardputer/C/gps}
REMOTE_TMP=${CARDPUTER_REMOTE_TMP:-/home/rogier/.cache/tmp}
ROWS=${CARDPUTER_ROWS:-17}
COLS=${CARDPUTER_COLS:-40}

exec "$ADB" -s "$DEVICE" shell -t "stty rows $ROWS cols $COLS; runuser -u rogier -- env TERM=xterm-256color TMPDIR='$REMOTE_TMP' '$REMOTE_DIR/gps'"
