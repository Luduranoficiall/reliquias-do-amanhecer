#!/bin/sh
# Compila o nucleo C++ de RELIQUIAS DO AMANHECER para WebAssembly
# (sem Emscripten, direto com clang + wasm-ld, sem biblioteca padrao:
# o jogo traz as proprias funcoes de memoria e matematica).
set -e
cd "$(dirname "$0")"
clang --target=wasm32 -std=c++17 -O2 -nostdlib -fno-exceptions -fno-rtti \
  -Wl,--no-entry -Wl,--export-memory \
  -Wl,--export=fb_ptr -Wl,--export=fb_w -Wl,--export=fb_h \
  -Wl,--export=game_init -Wl,--export=game_frame \
  -Wl,--export=set_pointer -Wl,--export=set_touch -Wl,--export=set_auto -Wl,--export=set_dif \
  -Wl,--export=get_state -Wl,--export=debug_goto \
  -Wl,--initial-memory=4194304 \
  -o game.wasm src/game.cpp
base64 -w 120 game.wasm > game.wasm.b64
echo "game.wasm gerado: $(stat -c%s game.wasm) bytes (e game.wasm.b64 para publicacao)"
