# Roadmap — ABDRS760

## Fase 1 — Scaffolding & GitHub
- [x] Crear carpeta y 4 documentos obligatorios (`README.md`, `CHANGELOG.md`, `HANDOFF.md`, `ROADMAP.md`).
- [x] Configurar `.gitignore` y `.antigravityignore`.
- [ ] Conectar remoto GitHub (`ajabadia/ABDRS760`).

## Fase 2 — Core Wrapper & WASM
- [ ] `DspSources.cmake` + `Source/Plugin/` (`PluginWrapper`, `0 %` JUCE).
- [ ] `dry/CMakeLists.txt` (`CLAP`, `VST3`, `AUv2`, `Standalone` + `ABDRS760_DrySmoke`).
- [ ] `wasm/CMakeLists.txt` + `build_wasm.bat` + `WebUI/public/wasm/*Worklet.js`.

## Fase 3 — WebUI & Cumplimiento Suite
- [ ] `StandaloneSynthShell` + `RolandS7xxEnginePanel` (`showHeaderBar: false`, `showPresetsTab: false`).
- [ ] `UnifiedBankModal` + `ensureWorkspaceGate` + `HardwareMidiModal` (`scanHardware`, `sendBulkDump`, `fetchBulkDump`).
- [ ] Tema Claro/Oscuro en `themeCatalog.js`, `0` colores literales CSS, `i18n` ES/EN.
- [ ] Faceplate `.webp`, `favicon.png` e icono standalone `.ico`.
