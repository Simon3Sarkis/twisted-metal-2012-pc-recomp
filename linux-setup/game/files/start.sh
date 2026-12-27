#!/bin/bash
# Twisted Metal on the Steam Deck and other Linux. This is the file that Steam starts. Settings, saves and the log of the last two starts are in the folder player
H=$(dirname "$(readlink -f "$0")"); P="$H/player"; S="$H/setup/setup.sh"
if [ "$1" = --setup ]; then exec "$S"; fi
mkdir -p "$P" && cd "$H/data" 2> /dev/null || { [ -x "$S" ] && exec "$S" --repair; exit 1; }
say() { echo "$1" > "$P/output.txt"; [ -x "$S" ] && exec "$S" --repair; command -v kdialog > /dev/null && kdialog --title "Twisted Metal" --error "$1" 2> /dev/null || { command -v zenity > /dev/null && zenity --error --title "Twisted Metal" --text "$1" 2> /dev/null; }; exit 1; }
[ -f "$H/files.json" ] || [ "$1" = --shaders ] || say "The installation is not complete. Start the setup again."
[ -d game/disc/PS3_GAME ] || say "The files of the game are missing. Start the setup again."
[ -f "$H/tmx_code.so" ] || say "tmx_code.so is missing. Start the setup again."
[ -x "$H/twisted-metal" ] || chmod +x "$H/twisted-metal" 2> /dev/null; [ -x "$H/twisted-metal" ] || say "The program may not be started from this drive."
# The shader compiler: ours only where the system has none. The decoder of the films: SteamOS has the right one; that of another Linux may be there and lack H.264 (Fedora), so there it is always ours
D=$(grep -c '^ID="\?steamos' /etc/os-release 2> /dev/null); L=$(/sbin/ldconfig -p 2> /dev/null || ldconfig -p 2> /dev/null); M=
case "$L" in *libshaderc_shared.so.1*) ;; *) M="$H/lib/shaders";; esac; [ "$D" = 1 ] || M="$M${M:+:}$H/lib/films"
[ -n "$M" ] && export LD_LIBRARY_PATH="$M${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# The settings of the first start: settings_first.ini is what suits the Deck and every PC with a graphics card of its own. Graphics that are built into the processor of another PC begin at 1280x720: at the size of the display they are too slow, and then the sound breaks off
first() {
  [ -f "$TMX_USER/settings.ini" ] && return; X="${TMX_TEST_SYS:-/sys}"; case "$(cat "$X/devices/virtual/dmi/id/product_name" 2> /dev/null)" in Jupiter|Galileo) W=display;; *) W=1280x720;; esac
  for c in "$X"/class/drm/card[0-9]; do case "$(cat "$c/device/vendor" 2> /dev/null)" in 0x10de) W=display;; 0x1002) m=$(cat "$c/device/mem_info_vram_total" 2> /dev/null); [ "${m:-0}" -ge 3000000000 ] 2> /dev/null && W=display;; 0x8086) [ -s "$c/lmem_total_bytes" ] || [ -e "$c/device/tile0/vram0" ] && W=display;; esac; done
  sed "s/^resolution = .*/resolution = $W/" "$H/settings_first.ini" > "$TMX_USER/settings.ini" 2> /dev/null
}
export TMX_USER="${TMX_USER:-$P}" TMX_LOG="${TMX_LOG:-$P/log.txt}" TMX_CONTROLLERS="${TMX_CONTROLLERS:-$H/gamecontrollerdb.txt}"
if [ "$1" = --shaders ]; then first; exec "$H/twisted-metal"; fi      # the setup: the programs for the graphics chip
T="Twisted Metal"
export PORT_SETUP="$S"; V="$H/new version"; if [ -e "$V/lock" ] && ! flock -n "$V/lock" true; then echo "The setup of a new version is working. Finish it there, or close it first." >&2; command -v notify-send > /dev/null && notify-send "$T" "The setup of a new version is working. Finish it there, or close it first."; exit 0; fi; [ -d "$V/unpacked" ] && rm -rf "${H:?}/new version/unpacked"      # "Check for updates": who asks the page, and what is left of an update that is done. Never while a setup makes the shaders: that may be the new one, out of this very folder
if [ -f "$TMX_LOG.spu.bin" ]; then K="$P/stop_$(date +%Y%m%d_%H%M%S)"; mkdir -p "$K"; mv -f "$TMX_LOG" "$TMX_LOG.spu.bin" "$K/"; fi      # a stop inside the sound or physics: kept for looking into it
[ -f "$TMX_LOG" ] && mv -f "$TMX_LOG" "${TMX_LOG%.txt}.before.txt"
[ -d "$H/from_pc" ] && [ -x "$S" ] && "$S" --first-save "$TMX_USER" "$H/from_pc" > /dev/null 2>&1      # the saved game of the PC version, when there is none here yet
first
"$H/twisted-metal" "$@" > "$P/output.txt" 2>&1; R=$?; [ $R = 78 ] && [ -x "$S" ] && exec "$S" --new-version get      # 78: the player wants the new version
exit $R
