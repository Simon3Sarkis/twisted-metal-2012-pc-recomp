#!/bin/bash
# make_ff2.sh    goes on where make_ff.sh stopped: the makefiles of the tests, which FFmpeg's own Makefile reads
set -e; cd "$(dirname "$0")"; S="${1:?the source of FFmpeg 4.4}"; tar -C "$S" --exclude=tests/ref --exclude=tests/data -cf - tests doc/Makefile doc/examples/Makefile | tar -C ff_src -xf -; grep -rlI $'\r' ff_src/tests ff_src/doc | tr '\n' '\0' | xargs -0 -r sed -i 's/\r$//'
cd ff_src; sed -i 's/ -Wl,-rpath,\$ / /' ffbuild/config.mak; nice -n 10 make -j12 > make.txt 2>&1 || { tail -n 12 make.txt; exit 1; }; mkdir -p ../films; for l in avcodec avutil; do cp "$(readlink -f lib$l/lib$l.so)" ../films/; done; ls -la ../films; bash ../glibc.sh ../films/*
