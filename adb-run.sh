#!/bin/sh
# Start het remote gebouwde programma in een interactieve ADB-terminal.
set -eu

ADB=${ADB:-adb}
DEVICE=${CARDPUTER_DEVICE:-CardputerZero-7a6a3f12}
REMOTE_DIR=${CARDPUTER_REMOTE_DIR:-/home/rogier/Cardputer/C/gps}
REMOTE_TMP=${CARDPUTER_REMOTE_TMP:-/home/rogier/.cache/tmp}
ROWS=${CARDPUTER_ROWS:-10}
COLS=${CARDPUTER_COLS:-45}

# -tt forceert een remote pty, ook als stdin geen terminal is (bijv. vanuit
# een script); met een enkele -t weigert adb de pty in dat geval.
exec "$ADB" -s "$DEVICE" shell -tt "stty rows $ROWS cols $COLS; runuser -u rogier -- env TERM=xterm-256color TMPDIR='$REMOTE_TMP' '$REMOTE_DIR/gps'"
