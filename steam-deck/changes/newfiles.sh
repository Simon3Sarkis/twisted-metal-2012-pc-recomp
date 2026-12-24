#!/bin/bash
# newfiles.sh   copies the new files of spu_functions.py out of the tree
cd "F:/Project PS3/work/deck-native"; for f in runtime/include/tmx/spu_functions.h runtime/src/effects_sound.cpp tests/spu/replay/log.h tests/spu/replay/record.cpp tests/spu/replay/replay.cpp; do mkdir -p changes/new/$(dirname $f); cp tree/$f changes/new/$f; done
