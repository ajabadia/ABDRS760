@echo off
setlocal enabledelayedexpansion

echo =======================================================
echo     ABDRS760 (Roland S-760 / S-7xx Sampler) - Standalone Build Pipeline
echo =======================================================

cd /d "%~dp0"

set "NO_PAUSE=0"
if /I "%~1"=="nopause" set "NO_PAUSE=1"
if /I "%~2"=="nopause" set "NO_PAUSE=1"

where node >nul 2>nul
if %ERRORLEVEL% neq 0 (
    if exist "%LOCALAPPDATA%\nvm\v24.21.0\node.exe" (
        set "PATH=%LOCALAPPDATA%\nvm\v24.21.0;%PATH%"
    ) else if exist "C:\Program Files\nodejs\node.exe" (
        set "PATH=C:\Program Files\nodejs;%PATH%"
    )
)

where cmake >nul 2>&1
if %ERRORLEVEL% neq 0 (
    echo [ERROR] cmake not found in PATH
    goto error_exit
)

where node >nul 2>&1
if %ERRORLEVEL% neq 0 (
    echo [ERROR] node not found in PATH
    goto error_exit
)

REM [1/5] Verify Parameter Registry codegen sync
if exist "..\ABDShared\Contracts\roland_s760_parameter_spec.json" (
    echo [1/5] Checking Parameter Registry codegen sync...
    node "..\ABDShared\Scripts\registry\cli.mjs" --input ..\ABDShared\Contracts\roland_s760_parameter_spec.json --cpp Source\Generated\ParameterRegistry.gen.h --js WebUI\src\contracts\registry.gen.js --namespace ABDRS760::Registry --check
    if !ERRORLEVEL! neq 0 goto error_exit
)

REM [2/5] Configure & build C++20 Headless Smoke Test
if exist "CMakeLists.txt" (
    echo [2/5] Configuring ^& building C++20 Headless Tests...
    cmake -B build_headless -S .
    if !ERRORLEVEL! neq 0 goto error_exit
    cmake --build build_headless --config Release --parallel
    if !ERRORLEVEL! neq 0 goto error_exit
    ctest --test-dir build_headless -C Release --output-on-failure
    if !ERRORLEVEL! neq 0 goto error_exit
)

REM [3/5] Compile WebAssembly DSP module and deploy to WebUI
if defined SKIP_WASM (
    echo [3/5] WASM skipped ^(SKIP_WASM=1^).
) else if exist "wasm\build_wasm.bat" (
    echo [3/5] Compiling WebAssembly ^(WASM^) and deploying to WebUI...
    pushd wasm
    call build_wasm.bat
    set WASM_ERR=!ERRORLEVEL!
    popd
    if !WASM_ERR! neq 0 goto error_exit
) else (
    echo [3/5] wasm\build_wasm.bat not found.
    goto error_exit
)

REM [4/5] Build offline WebUI bundle (WebUI\dist)
if defined SKIP_WEBUI (
    echo [4/5] WebUI build skipped ^(SKIP_WEBUI=1^).
) else (
    set "VITE_BIN="
    if exist "node_modules\.bin\vite.cmd" set "VITE_BIN=node_modules\.bin\vite.cmd"
    if not defined VITE_BIN if exist "..\node_modules\.bin\vite.cmd" set "VITE_BIN=..\node_modules\.bin\vite.cmd"
    if not defined VITE_BIN (
        echo [ERROR] vite.cmd not found. Run 'pnpm install' in D:\desarrollos\ABDSynths.
        goto error_exit
    )
    echo [4/5] Building WebUI bundle ^(WebUI\dist^)...
    call "!VITE_BIN!" build
    if !ERRORLEVEL! neq 0 goto error_exit
    if exist "..\ABDShared\Scripts\webui\build_webui.mjs" (
        node "..\ABDShared\Scripts\webui\build_webui.mjs" --dist "WebUI\dist"
        if !ERRORLEVEL! neq 0 goto error_exit
    )
)

REM [5/5] Build native PluginWrapper targets (CLAP / VST3 / VST2 / Standalone)
echo [5/5] Building native PluginWrapper targets ^(CLAP / VST3 / VST2 / Standalone^)...
taskkill /F /IM ABDRS760.exe >nul 2>nul
if not exist "build-dry\CMakeCache.txt" (
    cmake -S dry -B build-dry -G "Visual Studio 18 2026" -A x64 -DABD_AUTO_BUILD_WEBUI=OFF
) else (
    cmake -S dry -B build-dry -DABD_AUTO_BUILD_WEBUI=OFF
)
if !ERRORLEVEL! neq 0 goto error_exit
cmake --build build-dry --config Release --target ABDRS760_CLAP ABDRS760_VST3 ABDRS760_VST2 ABDRS760_Standalone ABDRS760_DrySmoke --parallel
if !ERRORLEVEL! neq 0 goto error_exit
build-dry\Release\ABDRS760_DrySmoke.exe
if !ERRORLEVEL! neq 0 goto error_exit

if exist "..\ABDShared\Scripts\webui\verify_embedded_bundle.mjs" if exist "build-dry\Release\ABDRS760.exe" (
    node "..\ABDShared\Scripts\webui\verify_embedded_bundle.mjs" --binary "build-dry\Release\ABDRS760.exe" --require index.html --require assets/
    if !ERRORLEVEL! neq 0 goto error_exit
)

echo =======================================================
echo  [OK] ABDRS760 Build ^& WASM Deploy Succeeded!
echo =======================================================
if "%NO_PAUSE%"=="0" pause
exit /b 0

:error_exit
echo [ERROR] ABDRS760 build pipeline failed.
if "%NO_PAUSE%"=="0" pause
exit /b 1
