# Acta T7.5 — Certificación QA, Seguridad, Clean Machine (`ABDRS760`)

- **Fecha:** `2026-12-22`
- **Versión:** `0.1.0`
- **Producto:** `ABDRS760` (`com.abdsynths.abdrs760` / VST3 TUID `414244535337363053594E5448303031`)
- **Checklist de Referencia:** `ABDShared/Docs/architecture/SUITE_COMPLIANCE_CHECKLIST.md`

## 1. Resultados de Gates Automáticos

| Gate | Comando / Herramienta | Resultado |
| :--- | :--- | :--- |
| Contratos CDD v2.0 & Codegen | `ABDShared/Scripts/registry/cli.mjs --check` | Pendiente |
| Dual-Host `ABDShared` & Temas | `ABDShared` `npx vitest run` | Pendiente |
| Adaptador Nativo & RT Guard | `ctest --test-dir build_headless -C Release` (`ABDRS760_DrySmoke`) | Pendiente |
| WebUI Compliance, I18n, A11y, MIDI, WASM | `npx vitest run` (`suiteCompliance`, `i18n`) | Pendiente |
| Producción Vite & WASM | `cmd /c wasm\build_wasm.bat` + `npx vite build` | Pendiente |
| Binarios Nativos (`build-dry/Release/`) | `ABDRS760_CLAP`, `ABDRS760_VST3`, `ABDRS760_VST2`, `ABDRS760_Standalone`, `ABDRS760_DrySmoke` | Pendiente |
| Bundle Embebido Standalone | `verify_embedded_bundle.mjs --binary build-dry\Release\ABDRS760.exe --require index.html --require assets/` | Pendiente |
| Escaneo de Seguridad (SAST) | `node ..\ABDShared\Scripts\qa\security_scan.mjs --root .` | Pendiente |
| Clean Machine (`0% JUCE`) | `dumpbin /DEPENDENTS build-dry\Release\ABDRS760.vst3` y `ABDRS760.exe` | Pendiente |
| `pluginval` Nivel 10 | `pluginval.exe --strictness-level 10 --skip-gui-tests --timeout-ms 120000 --validate build-dry\Release\ABDRS760.vst3` | Pendiente |

## 2. Conclusión

Los gates de software están definidos pero pendientes de ejecutar en CI. `Track H` (captura de hardware Roland S-760 físico) pendiente de conexión en `ABDAudioLab`.
