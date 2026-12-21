@echo off
setlocal
cd /d "%~dp0"
echo =======================================================
echo   ABDRS760 (Roland S-760 / S-7xx Sampler) - Build
echo =======================================================
call wasm\build_wasm.bat
if errorlevel 1 exit /b 1
call pnpm build
if errorlevel 1 exit /b 1
cmake -S dry -B build-dry
if errorlevel 1 exit /b 1
cmake --build build-dry --config Release --target ABDRS760_CLAP ABDRS760_VST3 ABDRS760_VST2 ABDRS760_Standalone ABDRS760_DrySmoke
if errorlevel 1 exit /b 1
build-dry\Release\ABDRS760_DrySmoke.exe
if errorlevel 1 exit /b 1
echo [OK] ABDRS760 Build Succeeded
exit /b 0
