#!/bin/bash
# make_ff.sh    libavcodec and libavutil 4.4 with nothing but the H.264 decoder (LGPL 2.1), from the source tree of the rexglue SDK
set -e; cd "$(dirname "$0")"; S="${1:?the source of FFmpeg 4.4}"
[ -d ff_src ] || { mkdir ff_src; tar -C "$S" --exclude=.git --exclude='config*.h' --exclude=tests --exclude=doc -cf - . | tar -C ff_src -xf -; mkdir -p ff_src/tests ff_src/doc; tar -C "$S" -cf - tests/Makefile doc/Makefile | tar -C ff_src -xf - ; grep -rlI $'\r' ff_src | tr '\n' '\0' | xargs -0 sed -i 's/\r$//'; }
cd ff_src; [ -f ffbuild/config.mak ] || ./configure --cc=clang-20 --disable-everything --disable-programs --disable-doc --disable-static --enable-shared --disable-autodetect --disable-network --disable-avdevice --disable-avformat --disable-avfilter --disable-swresample --disable-swscale --disable-postproc --enable-decoder=h264 --disable-debug --extra-ldflags='-Wl,-rpath,\$$ORIGIN' > conf.txt 2>&1 || { tail -5 conf.txt; exit 1; }
nice -n 10 make -j10 > make.txt 2>&1 || { tail -15 make.txt; exit 1; }; find . -name "*.so.*" -type f -o -name "*.so.5?" | xargs ls -la; bash ../glibc.sh libavcodec/libavcodec.so.58 libavutil/libavutil.so.56
