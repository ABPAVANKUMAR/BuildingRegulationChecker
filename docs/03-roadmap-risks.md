# BUILD-CHECK — Phase 1: Roadmap, Risks & Open Questions

Companion to `docs/01-requirements.md` and `docs/02-architecture.md`. Environment facts are in
`docs/ENVIRONMENT-CHECK.md`. **Each phase ends with runnable, tested output and waits for approval
before the next begins.**

---

## 1. Development roadmap

| Phase | Goal (exit criteria) | Files created in that phase |
|---|---|---|
| **1 — Requirements & architecture** ✅ (this phase) | Docs 01–03 + env check approved | `docs/01-requirements.md`, `02-architecture.md`, `03-roadmap-risks.md`, `ENVIRONMENT-CHECK.md` |
| **2 — Project scaffolding** | Empty-but-runnable skeleton: FastAPI hello + health endpoint in a venv, Vite React TS shell, `.gitignore`/`.env.example`, repo conventions. No features | `backend/app/main.py`, `backend/requirements.txt`, `frontend/` Vite scaffold, `README.md`, `.gitignore`, `.env.example` |
| **3 — Database & auth** | Users/roles/projects tables (Alembic), register/login/JWT, RBAC + project membership, audit log; API tests pass | `backend/app/models/`, `schemas/`, `core/security.py`, `api/v1/auth.py`, `users.py`, `projects.py`, `migrations/` |
| **4 — C DSA engine** | Linked list + stack in C, header contract, standalone C tests, ctypes bridge with session lifecycle; visualizer-ready snapshot API | `c-engine/include/buildcheck_dsa.h`, `c-engine/src/*.c`, `c-engine/tests/test_dsa.c`, `backend/app/dsa_bridge/` |
| **5 — Regulation library (data)** | Jurisdiction/regulation/version/rule tables + admin CRUD + seed data: **one demo rule (6.5 m², labelled demo)** + structure for verified rules. No legal threshold invented | `backend/app/models/regulations.py`, `rules.py`; `api/v1/regulations.py`, `rules.py`; `backend/scripts/seed_demo.py` |
| **6 — IFC import + selective extraction** | Upload/validation, rule-driven extraction plan, geometry+units, provenance table, Extraction Pipeline trace; tested on tiny fixture IFCs + owner's sample | `backend/app/ifc/`, `api/v1/models.py`, `extractions.py`; `data/fixtures/ifc/*.ifc` |
| **7 — Rule engine + findings + gaps** | Pure-function demo rule(s), assessment run with version pinning, findings with evidence, Gap Analysis (coverage vs compliance) | `backend/app/rules/engine.py`, `registry.py`; `api/v1/assessments.py`; `backend/app/gaps/` |
| **8 — Frontend primary UI** | Dashboard, My Projects, Import, New Assessment, Compliance Results, Gap Analysis, Reports pages wired to API (Recharts/Framer Motion/Lucide) | `frontend/src/features/{dashboard,projects,import,assessments,results,gaps,reports}/` |
| **9 — Technical + Admin UI, reports, review, assistant** | DSA Visualizer (real backend snapshots), Extraction Pipeline & Rule Trace pages; Regulation Library/Rule Mgmt/User Mgmt/Review pages; PDF+CSV reports; grounded AI assistant | `frontend/src/features/{dsa-visualizer,pipeline,rule-trace,admin,assistant}/`; `backend/app/reports/`, `assistant/` |
| **10 — Hardening & deployment** | Full test pass, CORS/config, Docker/Railway setup, PostgreSQL switch verified, README runbook | `Dockerfile`, `docker-compose.yml`, `backend/migrations/`, CI-style test script |

> Phases 4 and 5/6 are independent once Phase 3 lands and could swap order if the owner prefers
> seeing the C engine earlier — architecture does not change.

---

## 2. Risks

| Risk | Impact | Mitigation (built into architecture) |
|---|---|---|
| IFC files incomplete / inconsistent units / broken geometry | Wrong area → false Pass | Provenance + warnings; invalid geometry → `UNCERTAIN`; missing → `INCOMPLETE`, never defaulted (`docs/02 §4–5`) |
| Net vs gross area confusion | Rule applied to wrong quantity | `area_basis` on the rule version; shown in UI/report |
| ctypes crashes (wrong signature, double-free, leak) | Backend dies, demo fails | Opaque handles, header-as-contract tests, C-owns-memory rule, bounded sessions |
| Scope creep (fire/structural/accessibility "real" checks) | Missed deadline, unsafe claims | Those categories exist as **gap items** (`NOT_IMPLEMENTED`) until a verified source + owner confirms them |
| Invented legal thresholds | Academic/legal credibility damage | Thresholds only as versioned rows w/ verified source; demo rule labelled |
| AI assistant invents clauses | Misleading advice | Grounding-only design (FR-AI-01); refusal path; citations required |
| Dev-machine toolchain gaps (see ENVIRONMENT-CHECK) | Phase 2/4 blocked | Explicit install decisions needed **before** Phase 2 (Node LTS, MinGW-w64 or MSVC, Git) |
| Railway/Linux `.so` vs Windows `.dll` drift | Works locally, breaks deployed | Same C sources, loader by `os.name`, Phase 10 verifies both |

---

## 3. Assumptions (confirm or correct at Phase 1 approval)

1. Single-tenant prototype; no email verification / password reset in v1 (can add in Phase 3).
2. One IFC file per model version; no federated/multi-file models.
3. Reports generated server-side (PDF via a Python lib such as ReportLab; CSV via stdlib) — final lib chosen in Phase 9.
4. AI Assistant is rules/findings-grounded Q&A over the assessment record (no external LLM key assumed — provider is an open question below).
5. SQLite for all local dev; PostgreSQL only required at deployment (Phase 10).
6. English UI; jurisdiction names/codes entered as data, not hard-coded.

---

## 4. Unresolved technical questions (need owner input)

| # | Question | Why it blocks |
|---|---|---|
| Q1 | **Which jurisdiction(s)?** (country/region/building type) and do you have official regulation documents/URLs to source thresholds from? | Phase 5 seed data; without this, only the labelled 6.5 m² demo rule can exist |
| Q2 | Can you supply **1–2 sample IFC files** (ideally ones with rooms/spaces + quantities) for extraction testing? | Phase 6 verification; tiny hand-made fixtures alone are not enough |
| Q3 | Net or gross floor area for the demo room-area rule — and which quantity set name do your sample IFCs use? | Phase 6/7 correctness |
| Q4 | C compiler choice on this Windows machine: **MinGW-w64 (gcc)** or Visual Studio Build Tools (MSVC `cl`)? | Phase 4 build; MinGW recommended (same toolchain as Linux deploy) |
| Q5 | Node.js LTS install approval (needed for Phase 2 frontend scaffold)? | Phase 2 blocked until installed |
| Q6 | Git install + remote hosting (GitHub?) approval? | Version control for all phases |
| Q7 | AI Assistant: local-only summarisation vs external LLM API (needs key/budget + data-egress decision)? | Phase 9 scope |
| Q8 | Deploy target confirm: Railway (Docker) vs other Linux host; PostgreSQL needed on Railway from day one? | Phase 10 |
| Q9 | Any university/marker requirements (e.g. specific DSA demos, report format, viva) to design the Visualizer/Trace pages around? | Phase 9 polish |

---

## 5. Dependencies required (summary — details in ENVIRONMENT-CHECK.md)

**Already present:** Python 3.11.9 + pip; FastAPI/SQLAlchemy/Pydantic/uvicorn/pytest (global — will be pinned in a project venv); VS Code 1.150.0; winget available as installer.
**Missing — install only on your approval:** Node.js LTS + npm; a C compiler (MinGW-w64 recommended); Git; IfcOpenShell (Python package, into the project venv in Phase 2/6).
