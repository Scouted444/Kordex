#!/bin/sh
# Builds the browser / iPhone version of Kordex into ./site (needs emscripten: emcc on PATH).
set -e
cd "$(dirname "$0")/.."
mkdir -p site
emcc -O3 -ffast-math -Isrc src/*.c -o site/kordex.js \
  -sUSE_SDL=2 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=1048576 \
  -sFORCE_FILESYSTEM=1 -lidbfs.js \
  -sEXPORTED_FUNCTIONS=_main,_kordex_start -sEXPORTED_RUNTIME_METHODS=ccall,FS \
  -sENVIRONMENT=web
cp web/index.html web/manifest.json site/
python3 - <<'PY'
import io, sys
sys.path.insert(0, 'tools')
from make_icon import emblem
from PIL import Image
b = io.BytesIO(); emblem(1024).write_to_png(b); big = Image.open(b).convert('RGBA')
for s in (512, 192):
    big.resize((s, s), Image.LANCZOS).save(f'site/icon-{s}.png')
# iOS home-screen icons are square with no transparency
bg = Image.new('RGBA', (1024, 1024), (17, 17, 20, 255)); bg.alpha_composite(big)
bg.convert('RGB').resize((180, 180), Image.LANCZOS).save('site/icon-180.png')
PY
echo "Built site/ - serve it over http(s) and open index.html"
