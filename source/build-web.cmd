@echo off
setlocal
cd /d "%~dp0"
if not exist build\public mkdir build\public
python web\prepare.py || exit /b 1
rustc --target wasm32-unknown-emscripten --edition 2021 -C opt-level=3 -C panic=abort --crate-type staticlib src/world.rs -o build/web/world.a || exit /b 1
call build\emsdk\emsdk_env.bat >nul 2>&1
em++ -std=c++20 -O3 -Ibuild/web web/game.cpp build/web/world.a -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=2097152 -sENVIRONMENT=web -sFILESYSTEM=0 -sEXPORTED_RUNTIME_METHODS=HEAP16 -sEXIT_RUNTIME=0 -o build/web/ambar.js || exit /b 1
copy /Y build\web\ambar.wasm build\public\ambar.wasm >nul
call build\webtools\node_modules\.bin\esbuild.cmd build\web\ambar.js --minify --legal-comments=none --outfile=build\public\ambar.js || exit /b 1
endlocal
call web\package.cmd
