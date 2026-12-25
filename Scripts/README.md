# Scripts — ABDRS760

Aquí viven los scripts de construcción y sincronización de contratos del sintetizador ABDRS760.

## Scripts recomendados (pendientes de crear)

| Script | Propósito |
|--------|-----------|
| `sync_s760_contracts.mjs` | Sincroniza contratos CDD v2.0 entre `../ABDShared/Contracts/roland_s760_parameter_spec.json`, `Source/Generated/ParameterRegistry.gen.h` y `WebUI/src/contracts/registry.gen.js` |
| `build_s760_bank.py` | Construye el banco de fábrica `.abdbank` para el S-760 |

## Uso del registro de parámetros

```bash
node ../ABDShared/Scripts/registry/cli.mjs \
  --input ../ABDShared/Contracts/roland_s760_parameter_spec.json \
  --cpp Source/Generated/ParameterRegistry.gen.h \
  --js WebUI/src/contracts/registry.gen.js \
  --namespace ABDRS760::Registry \
  --check
```
