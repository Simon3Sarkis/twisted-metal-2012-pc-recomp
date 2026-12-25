#!/bin/bash
# report_test.sh [--mutants]   (Linux or WSL, in the tree; O=folder of the build, whose objects it takes) builds and runs report_test.cpp; KEEP=FILE keeps the program, for a run on the Deck (FILE FOLDER, SHOW=1 prints about.txt); --mutants plants mistakes in runtime/linux/report_here.inl, each must be noticed
cd "$(dirname "$(readlink -f "$0")")/../.." || exit 1; O=${O:-../out}; T=$(mktemp -d); trap 'rm -r "$T"' EXIT; C="${CXX:-/usr/lib/llvm-20/bin/clang++}"; L=launcher
F="-std=c++20 -O1 -g1 -fms-extensions -stdlib=libc++ -march=haswell -w -D_stricmp=strcasecmp -D_strnicmp=strncasecmp -DUNICODE -D_UNICODE -DNOMINMAX -DTMX_INPUT_LAYER=1 -DTMX_OVERLAY=1 -Iruntime/linux/include -Iruntime/include -Ithird_party -Iruntime/src -I$L/third_party/sdl3/include"
R=(); for o in "$O"/obj/linux_*.o; do case $o in */linux_start.o|*/linux_failure.o|*/linux_not_here.o|*/linux_saves_here.o) ;; *) R+=("$o");; esac; done
one() { "$C" $F -I"$1" -c "$1/launcher/src/report.cpp" -o "$1/r.o" 2> "$1/err" && "$C" $F -c tests/linux/report_test.cpp -o "$1/t.o" 2>> "$1/err" && "$C" -stdlib=libc++ -static-libstdc++ -fuse-ld=/usr/lib/llvm-20/bin/ld.lld -Wl,--gc-sections -Wl,--no-dependent-libraries -Wl,--unresolved-symbols=ignore-all "$1/t.o" "$1/r.o" "$O/obj/ui_options.o" "${R[@]}" ../sdl/libSDL3.a /usr/lib/llvm-20/lib/libc++abi.a -lpthread -ldl -lm -o "$1/t" 2>> "$1/err" || { echo "does not build"; grep -E "error|undefined" "$1/err" | cut -c1-200 | head -8; return 2; }; mkdir "$1/d"; timeout 30 "$1/t" "$1/d" > "$1/out" 2>&1; }
copy() { mkdir -p "$1/launcher/src" "$1/runtime/linux"; cp $L/src/*.h $L/src/report.cpp "$1/launcher/src/"; cp runtime/linux/report_here.inl "$1/runtime/linux/"; }
copy "$T/a"; one "$T/a"; r=$?; cat "$T/a/out" 2> /dev/null; [ -n "$KEEP" ] && cp "$T/a/t" "$KEEP"; [ "$1" = --mutants ] && [ $r = 0 ] || exit $r; n=0; ok=0
while IFS='|' read -r from to; do [ -z "$from" ] && continue; n=$((n+1)); D="$T/m$n"; copy "$D"; FROM="$from" TO="$to" python3 - "$D/runtime/linux/report_here.inl" <<'P' || { echo "NOT THERE ONCE: $from"; continue; }
import os, sys
p = sys.argv[1]; s = open(p, encoding='utf8').read(); a = os.environ['FROM']; sys.exit(1) if s.count(a) != 1 else open(p, 'w', encoding='utf8').write(s.replace(a, os.environ['TO']))
P
one "$D" > /dev/null; q=$?; if [ $q = 0 ]; then echo "NOT NOTICED: $from -> $to"; elif [ $q = 2 ]; then echo "does not build: $from"; else ok=$((ok+1)); fi; done < tests/linux/report_test.mutants.txt
echo "$ok of $n mistakes noticed"; [ $ok = $n ]
