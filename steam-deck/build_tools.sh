#!/bin/bash
# Builds the translator: bash build_tools.sh
cd "$(dirname "$0")"; mkdir -p build/tools
CL="/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/x64/bin/clang-cl.exe"
"$CL" -nologo -std:c++20 -O2 -EHsc -W4 -D_CRT_SECURE_NO_WARNINGS tools/ppu/main.cpp tools/ppu/analyze.cpp tools/ppu/emit.cpp -Febuild/tools/ppu.exe -Fobuild/tools/
