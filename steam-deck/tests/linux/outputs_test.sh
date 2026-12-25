#!/bin/bash
# outputs_test.sh [--mutants]   (Linux or WSL, in the tree) builds and runs outputs_test.cpp; --mutants plants mistakes in sound_devices.inl and sound_device.inl, each must be noticed
cd "$(dirname "$(readlink -f "$0")")/../.." || exit 1; T=$(mktemp -d); trap 'rm -r "$T"' EXIT; C="${CXX:-/usr/lib/llvm-20/bin/clang++}"
one() { "$C" -std=c++20 -O1 -g1 -fms-extensions -stdlib=libc++ -static-libstdc++ -march=haswell -w -I"$1/runtime/linux/include" -I"$1/runtime/include" -I"$1/runtime/src" -Ilauncher/third_party/sdl3/include -Ithird_party "$1/tests/linux/outputs_test.cpp" -o "$1/t" -lpthread /usr/lib/llvm-20/lib/libc++abi.a 2> "$1/err" || { echo "does not build"; grep -E "error|undefined" "$1/err" | cut -c1-200 | head -8; return 2; }; timeout 30 "$1/t" > "$1/out"; }
copy() { mkdir -p "$1/runtime" "$1/tests/linux"; ln -s "$PWD/runtime/include" "$PWD/runtime/src" "$1/runtime/"; mkdir "$1/runtime/linux"; ln -s "$PWD/runtime/linux/include" "$1/runtime/linux/"; cp runtime/linux/sound_device*.inl "$1/runtime/linux/"; cp tests/linux/outputs_test.cpp "$1/tests/linux/"; }
copy "$T/a"; one "$T/a"; r=$?; cat "$T/a/out"; [ "$1" = --mutants ] || exit $r; [ $r = 0 ] || exit $r; n=0; ok=0
while IFS='|' read -r f from to; do [ -z "$f" ] && continue; n=$((n+1)); D="$T/m$n"; copy "$D"; FROM="$from" TO="$to" python3 - "$D/runtime/linux/$f" <<'P' || { echo "NOT THERE ONCE: $from"; continue; }
import os, sys
p = sys.argv[1]; s = open(p, encoding='utf8').read(); a = os.environ['FROM']; sys.exit(1) if s.count(a) != 1 else open(p, 'w', encoding='utf8').write(s.replace(a, os.environ['TO']))
P
one "$D"; q=$?; if [ $q = 0 ]; then echo "NOT NOTICED: $from -> $to"; elif [ $q = 2 ]; then echo "does not build: $from"; else ok=$((ok+1)); fi; done < tests/linux/outputs_test.mutants.txt
echo "$ok of $n mistakes noticed"; [ $ok = $n ]
