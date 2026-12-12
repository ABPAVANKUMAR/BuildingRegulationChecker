# BUILD-CHECK — Environment Inspection (Phase 1)

> Inspected 2026-12-12 via Windows PowerShell on this machine. **Nothing was installed.**
> Commands used: `python --version`, `python -m pip --version`, `node/npm/npx --version`,
> `gcc/cc/clang/cl --version`, `git/code --version`, plus PATH/location probes and `pip list`.

## Results

| Tool | Result | Detail |
|---|---|---|
| **Python** | ✅ 3.11.9 | `C:\Users\DELL\AppData\Local\Programs\Python\Python311\python.exe` (64-bit, MSC v.1938). `py` launcher **not** on PATH — use `python` directly |
| **pip** | ✅ 26.3 | Bundled with the above Python |
| **Python packages (global)** | ⚠️ partially present | Present: `fastapi 0.167.0`, `uvicorn 0.54.0`, `SQLAlchemy 2.1.10`, `pydantic 2.14.4`, `pytest 9.2.0`, `python-jose`, `reportlab`. **Missing: `ifcopenshell`** (`ModuleNotFoundError`). Phase 2 will pin everything in a project `.venv` rather than relying on globals |
| **Node.js / npm / npx** | ❌ Not installed | Not on PATH; `C:\Program Files\nodejs\node.exe` does not exist. Frontend (Phase 2/8) cannot start until installed |
| **C compiler** | ❌ None found | `gcc`, `cc`, `clang`, `cl` all unrecognised; no MinGW (`C:\mingw64`), no MSYS2 (`C:\msys64`). C engine (Phase 4) blocked until a compiler is installed |
| **Git** | ❌ Not installed | Not on PATH; `C:\Program Files\Git\bin\git.exe` does not exist |
| **VS Code** | ✅ 1.150.0 (x64) | `code` on PATH (`…\Microsoft VS Code\bin\code.cmd`); editor present at `%LOCALAPPDATA%\Programs\Microsoft VS Code\Code.exe` |
| **WSL** | ❌ Not installed | `wsl --status` → not installed |
| **Docker** | ❌ Not installed | Not recognised |
| **winget** | ✅ v1.30.320 | Available — can install the missing tools if/when you approve |
| **Chocolatey** | ❌ Not installed | — |

## What this means per phase

- **Phase 2 (scaffolding)** needs: Node.js LTS (frontend) — backend skeleton can start with Python alone.
- **Phase 4 (C engine)** needs: a C compiler. Recommendation: **MinGW-w64** (provides `gcc`; same
  compiler family used on Linux deployment, so `.dll`/`.so` behaviour matches). Alternative: Visual
  Studio Build Tools (MSVC `cl`) — workable, but a second toolchain to reason about.
- **Phase 6 (IFC)** needs: `ifcopenshell` pip package → installed into the project venv, not globally.
- **Any phase** benefits from: Git (version control, diffs, rollback).

## Proposed install commands (for your approval — NOT run)

```powershell
winget install OpenJS.NodeJS.LTS
winget install Git.Git
winget install BrechtSanders.WinLibs.POSIX.UCRT   # MinGW-w64 gcc (recommended for Phase 4)
# IfcOpenShell goes into the project venv in Phase 2/6, not globally:
#   python -m venv .venv ; .venv\Scripts\pip install ifcopenshell
```

Tell me which of these you approve (or your preferred alternatives), and Phase 2 will proceed on that basis.
