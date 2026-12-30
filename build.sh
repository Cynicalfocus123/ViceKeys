#!/bin/sh
# Builds dist/ViceKeys.dll and dist/ViceKeys.exe with zig's C++ compiler (pip install ziglang), then writes the ZIP
# and the SHA-256 checksums. PYTHON picks another python, e.g. PYTHON=/path/to/venv/python ./build.sh
cd "$(dirname "$0")" && mkdir -p dist || exit 1
"${PYTHON:-python}" -m ziglang c++ -target x86_64-windows-gnu -std=c++17 -O2 -DNDEBUG -DUNICODE -Wall -Wextra \
    -Wno-cast-function-type -Wno-missing-field-initializers -shared -s \
    src/vicekeys.cpp src/keys.cpp src/core.cpp src/store.cpp src/engine.cpp -o dist/ViceKeys.dll || exit 1
"${PYTHON:-python}" -m ziglang c++ -target x86_64-windows-gnu -std=c++17 -O2 -DNDEBUG -DUNICODE -Wall -Wextra \
    -Wno-missing-field-initializers src/app.cpp src/editor.cpp src/store.cpp src/core.cpp src/keys.cpp \
    -o dist/ViceKeys.exe -Wl,--subsystem,windows -luser32 -lgdi32 -lcomdlg32 -lshell32 -lole32 || exit 1
rm -f dist/*.pdb dist/*.lib
"${PYTHON:-python}" package/make_zip.py || exit 1
(cd dist && sha256sum -b -- ViceKeys.dll ViceKeys.exe ViceKeys.zip > SHA256SUMS.txt) || exit 1
awk 'FNR == NR { sums = sums $0 "\n"; next }
     /<!-- sha256 -->/ { print; printf "```\n%s```\n", sums; skip = 1; next }
     /<!-- \/sha256 -->/ { skip = 0 }
     !skip' dist/SHA256SUMS.txt README.md > README.new && mv README.new README.md
cat dist/SHA256SUMS.txt
