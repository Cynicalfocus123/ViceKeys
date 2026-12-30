#!/bin/sh
# Builds everything into dist/: the DLL (Rust, dll/), the window (C++, src/), the ZIP and the SHA-256 checksums.
# Needs Python with ziglang (pip install ziglang) and Rust 1.98.1 in $RUST (see build_dll.py).
cd "$(dirname "$0")" && mkdir -p dist || exit 1
py="${PYTHON:-python}"
"$py" build_dll.py || exit 1
"$py" -m ziglang c++ -target x86_64-windows-gnu -std=c++17 -O2 -DNDEBUG -DUNICODE -Wall -Wextra \
    -Wno-missing-field-initializers src/app.cpp src/editor.cpp src/store.cpp src/core.cpp src/keys.cpp \
    -o dist/ViceKeys.exe -Wl,--subsystem,windows -luser32 -lgdi32 -lcomdlg32 -lshell32 -lole32 || exit 1
rm -f dist/*.pdb dist/*.lib
"$py" package/make_zip.py || exit 1
(cd dist && sha256sum -b -- ViceKeys.dll ViceKeys.exe ViceKeys.zip > SHA256SUMS.txt) || exit 1
awk 'FNR == NR { sums = sums $0 "\n"; next }
     /<!-- sha256 -->/ { print; printf "```\n%s```\n", sums; skip = 1; next }
     /<!-- \/sha256 -->/ { skip = 0 }
     !skip' dist/SHA256SUMS.txt README.md > README.new && mv README.new README.md
cat dist/SHA256SUMS.txt
