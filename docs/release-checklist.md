# Release Checklist — waveod

Checklist obrigatório antes de criar qualquer tag de release (`vX.Y.Z`).
A ferramenta `tools/version.py check` valida automaticamente que todos os
arquivos de versão estão sincronizados; se algum estiver divergente, o CI falha.

## Arquivos de versão (devem estar idênticos)

| Arquivo | Campo | Exemplo |
|---|---|---|
| `VERSION` | linha única | `0.6.3` |
| `studio/pyproject.toml` | `version = "..."` | `0.6.3` |
| `studio/ui/package.json` | `"version": "..."` | `0.6.3` |

> ⚠️ **Atenção:** atualizar apenas o `VERSION` não é suficiente. O CI roda
> `python tools/version.py check` que compara os três arquivos e falha se
> houver divergência. Use sempre os três.

## Passos para uma nova release

1. **Atualize a branch base** (regra 0 do AGENTS.md):
   ```bash
   git fetch origin --tags && git fetch fork
   tools/sync_upstream.sh --check
   tools/sync_upstream.sh # se houver updates do Marcos
   ```

2. **Atualize os três arquivos de versão** para o novo número:
   ```bash
   # Edite VERSION, studio/pyproject.toml e studio/ui/package.json
   # Ou use sed/edição em lote — mas valide em seguida:
   python3 tools/version.py check # deve retornar "ok X.Y.Z"
   ```

3. **Valide localmente** antes de commitar:
   ```bash
   python3 tools/i18n.py check --strict
   python3 tools/wvbuild.py host && build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin
   python3 tools/check_settings_tuner.py
   ```

4. **Commit, tag e push:**
   ```bash
   git add VERSION studio/pyproject.toml studio/ui/package.json
   git commit -m "chore: bump version to X.Y.Z"
   git tag vX.Y.Z
   git push fork main --tags
   ```

5. **Verifique o CI** no fork (`PedroCamargo-dev/waveod`):
   ```bash
   gh run list --repo PedroCamargo-dev/waveod --limit 5
   ```
   Os workflows esperados são:
   - **Release firmware** (disparado por `push: tags: ['v*']`)
   - **Android app** (disparado por paths ou tag)
   - **Tag a release** (se configurado)

## Dependências do CI (release.yml)

O job `tests` do workflow de release requer estes pacotes no runner Ubuntu:
- `clang`, `ninja-build` — compilação do firmware host
- `libsdl2-dev` — SDL2 para o simulador/testes host
- `python3-venv`, `python3-gi`, `libgtk-3-0`, `libportaudio2` — Studio Linux
- `gir1.2-webkit2-4.1` (ou `4.0`) — WebView para o Studio

Se o CI falhar com `Package 'sdl2' not found`, verifique se `libsdl2-dev`
está listado no step "clang, Ninja and SDL2" do `.github/workflows/release.yml`.

## Erros comuns

| Sintoma | Causa | Correção |
|---|---|---|
| `VERSION X.Y.Z, pyproject A.B.C, package.json A.B.C` | Versões dessincronizadas | Atualize os três arquivos antes de taggear |
| `Package 'sdl2' not found` | `libsdl2-dev` ausente no runner | Adicione ao `apt-get install` no workflow |
| `Variable 'p' must be initialized` (Kotlin) | Bug em `Screens.kt` já corrigido na main | Crie a tag a partir da main atualizada |
| Tag criada mas CI não dispara | Tag não matcha `v*` ou foi criada antes do push | Verifique `on: push: tags: ['v*']` no workflow |

## Referências

- [`docs/releasing.md`](releasing.md) — processo completo de release (Marcos)
- [`AGENTS.md`](../AGENTS.md) — regra 0 (branch atualizada) e regras do projeto
- [`tools/version.py`](../tools/version.py) — validador de versão
- [`.github/workflows/release.yml`](../.github/workflows/release.yml) — workflow de release