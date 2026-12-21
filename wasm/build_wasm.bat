@echo off
setlocal
cd /d "%~dp0"
if exist "D:\desarrollos\emsdk\emsdk_env.bat" call "D:\desarrollos\emsdk\emsdk_env.bat"
emcmake cmake -G Ninja -S . -B build_wasm -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG"
if errorlevel 1 exit /b 1
cmake --build build_wasm
if errorlevel 1 exit /b 1
if not exist "..\WebUI\public\wasm" mkdir "..\WebUI\public\wasm"
copy /y "build_wasm\abdrs760_dsp.wasm" "..\WebUI\public\wasm\" >nul
copy /y "build_wasm\abdrs760_dsp.js" "..\WebUI\public\wasm\" >nul
if not exist "..\WebUI\src\wasm" mkdir "..\WebUI\src\wasm"
copy /y "build_wasm\abdrs760_dsp.wasm" "..\WebUI\src\wasm\" >nul
copy /y "build_wasm\abdrs760_dsp.js" "..\WebUI\src\wasm\" >nul
exit /b 0
