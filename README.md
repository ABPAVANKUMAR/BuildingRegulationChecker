# BUILD-CHECK

BIM-based building regulation compliance checking (see `docs/01-requirements.md`).
**Current phase: 2 — initial project scaffolding.** No IFC processing, compliance
rules, C DSA engine, authentication, or AI assistant yet.

## Prerequisites

- Python 3.11 + project virtual environment at `.venv` (already created)
- Node.js + npm (use `npm.cmd` in PowerShell)
- Configuration: copy `.env.example` to `.env` at the project root if you want to
  override defaults (not required for the Phase 2 defaults to work)

## Backend (FastAPI)

From the project root, using the venv interpreter explicitly:

```powershell
.venv\Scripts\python.exe -m pip install -r backend\requirements.txt
.venv\Scripts\python.exe -m uvicorn app.main:app --app-dir backend --reload --port 8000
```

Health checks:

- `GET http://localhost:8000/health`
- `GET http://localhost:8000/api/v1/health`

Both return `{"app": "BUILD-CHECK", "status": "ok", "version": "0.1.0"}`.
Interactive API docs: `http://localhost:8000/docs`.

Backend tests (from the project root):

```powershell
.venv\Scripts\python.exe -m pytest backend\tests -v
```

## Frontend (React + Vite + TypeScript + Tailwind CSS)

```powershell
cd frontend
npm.cmd install
npm.cmd run dev        # http://localhost:5173
npm.cmd run build      # production build into frontend/dist
```

The landing page performs a live Axios call to the backend health endpoint.
If the backend is not running it says so instead of faking a result.
Optional: set `VITE_API_BASE_URL` in `frontend/.env.local` (see `.env.example` at
the project root) if the backend is not on `http://localhost:8000/api/v1`.

## Project layout

```
backend/    FastAPI app (app/main.py, app/core, app/db placeholder, app/api/v1)
frontend/   Vite React TS shell (src/App.tsx landing + health test)
docs/       Phase 1 requirements, architecture, roadmap, environment check
data/       uploads (git-ignored) and test fixtures (later phases)
```

## Status

Phase 2 stops at scaffolding. Phase 3 (database models + authentication) starts
only after approval. See `docs/03-roadmap-risks.md`.
