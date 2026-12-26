#!/bin/bash
# play.sh DATA     for RecompLauncher: starts the game that was made in DATA
S="$1/start.sh"; shift; [ -f "$S" ] && [ -f "$(dirname "$S")/files.json" ] || { echo "The game has not been set up yet, or files of it are missing. Set it up in RecompLauncher."; exit 2; }
exec "$S" "$@"
