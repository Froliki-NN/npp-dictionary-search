#!/usr/bin/env bash
set -euo pipefail
# Pass the bin folder of the official llvm-mingw toolchain as the first argument.
compiler_bin=$(realpath "${1:?Usage: build-linux.sh /path/to/llvm-mingw/bin}")
project_dir=$(cd "$(dirname "$0")/.." && pwd)
cd "$project_dir"
for arch in x64 x86; do
  if [[ "$arch" == x64 ]]; then target=x86_64; else target=i686; fi
  mkdir -p "build/$arch"
  "$compiler_bin/$target-w64-mingw32-windres" --codepage=65001 -I src src/plugin.rc -O coff -o "build/$arch/plugin.res"
  "$compiler_bin/$target-w64-mingw32-g++" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static -shared \
    -I vendor src/plugin.cpp src/core.cpp "build/$arch/plugin.res" \
    -o "build/$arch/DictionarySearch.dll" -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -Wl,--no-insert-timestamp
 done
