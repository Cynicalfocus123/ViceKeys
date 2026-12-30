#!/bin/sh
# Builds dist/ViceKeys.dll with zig's C++ compiler (pip install ziglang) and dist/ViceKeys.zip, then writes the SHA-256
# of both to dist/SHA256SUMS.txt and into README.md.
# PYTHON picks another python, e.g. PYTHON=/path/to/venv/python ./build.sh
cd "$(dirname "$0")" && mkdir -p dist || exit 1
"${PYTHON:-python}" -m ziglang c++ -target x86_64-windows-gnu -std=c++17 -O2 -DNDEBUG -DUNICODE -Wall -Wextra \
    -Wno-cast-function-type -Wno-missing-field-initializers -shared -s src/vicekeys.cpp src/keys.cpp src/core.cpp src/store.cpp src/ui.cpp src/engine.cpp -o dist/ViceKeys.dll || exit 1
rm -f dist/*.pdb dist/*.lib
"${PYTHON:-python}" package/make_zip.py || exit 1
(cd dist && sha256sum -b -- *.dll *.zip > SHA256SUMS.txt) || exit 1
awk 'FNR == NR { sums = sums $0 "\n"; next }
     /<!-- sha256 -->/ { print; printf "```\n%s```\n", sums; skip = 1; next }
     /<!-- \/sha256 -->/ { skip = 0 }
     !skip' dist/SHA256SUMS.txt README.md > README.new && mv README.new README.md
cat dist/SHA256SUMS.txt
