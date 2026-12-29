#!/bin/sh
# Start het programma interactief op de Cardputer via SSH (met pty).
# Gebruik in Host-mode; geef optioneel "sim" mee voor de simulatie of
# een ander apparaatpad, bijv.:  ./ssh-run.sh sim
set -eu

SSH=${SSH:-ssh}
HOST=${CARDPUTER_SSH_HOST:-rogier@192.168.129.58}
REMOTE_DIR=${CARDPUTER_REMOTE_DIR:-/home/rogier/Cardputer/C/gps}
REMOTE_TMP=${CARDPUTER_REMOTE_TMP:-/home/rogier/.cache/tmp}
ROWS=${CARDPUTER_ROWS:-10}
COLS=${CARDPUTER_COLS:-45}
ARG=${1:-}

# -tt forceert een pty, ook als stdin geen terminal is (bijv. vanuit een
# script).  De remote stty zet daarna de juiste schermaafmeting.
exec "$SSH" -tt -o BatchMode=yes "$HOST" \
    "stty rows $ROWS cols $COLS; env TERM=xterm-256color TMPDIR='$REMOTE_TMP' '$REMOTE_DIR/gps' $ARG"
