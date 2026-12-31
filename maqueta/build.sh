#!/bin/sh
# Genera la maqueta HTML con el mismo codigo del plugin compilado a WebAssembly.
# Uso: maqueta/build.sh salida.html mat-fet [mat-vox ...]   (necesita emscripten y python3)
set -e
cd "$(dirname "$0")/.."
out=$1; shift
tmp=$(mktemp -d)
for p in "$@"; do
    core=$(sed -n 's/.*CORE \([A-Za-z0-9]*\).*/\1/p' plugins/$p/CMakeLists.txt)
    name=$(sed -n 's/.*NAME "\([^"]*\)".*/\1/p' plugins/$p/CMakeLists.txt)
    em++ -std=c++17 -O2 -fno-exceptions -Ishared -Iplugins/$p -DMAT_CORE=$core "-DMAT_CORE_HEADER=\"$core.h\"" "-DMAT_NAME=\"$name\"" \
        shared/Web.cpp --no-entry -s STANDALONE_WASM -s ALLOW_MEMORY_GROWTH=1 \
        -s EXPORTED_FUNCTIONS=_paramPtr,_meterPtr,_barPtr,_leftPtr,_rightPtr,_tracePtr,_resize,_render,_describe -o $tmp/$p.wasm
done
python3 - "$out" "$tmp" "$@" <<'PY'
import base64, json, sys
out, tmp, names = sys.argv[1], sys.argv[2], sys.argv[3:]
data = {n: base64.b64encode(open(f'{tmp}/{n}.wasm', 'rb').read()).decode() for n in names}
page = open('maqueta/plantilla.html', encoding='utf-8').read()
title = names[0].replace('-', '.') if len(names) == 1 else 'Plugins mat.mp3'
page = page.replace('/*WASM*/{}', json.dumps(data)).replace('TITULO', title)
open(out, 'w', encoding='utf-8').write(page)
PY
rm -r "$tmp"
