# BUILD-CHECK — Phase 1: Architecture

> Companion to `docs/01-requirements.md`. IDs (FR-/NFR-) trace to that document.
> **No code in this phase** — this is the blueprint every later phase builds to.

---

## 1. System architecture & component interactions

```mermaid
flowchart LR
    subgraph Client["Browser (React + Vite + TS + Tailwind)"]
        UI["Primary UI<br/>Dashboard · Projects · Results · Reports"]
        TECH["Technical UI<br/>DSA Visualizer · Pipeline · Trace"]
        ADMIN["Admin UI<br/>Regulations · Rules · Users · Review"]
    end
    subgraph Server["FastAPI backend (Python)"]
        API["API routers<br/>/api/v1/*"]
        AUTH["Auth: JWT + hashing<br/>RBAC + project permissions"]
        IMP["IFC import & validation<br/>(IfcOpenShell)"]
        EXT["Selective extractor<br/>rule-driven plan → provenance"]
        GEO["Geometry & unit<br/>normalization"]
        ENG["Rule engine<br/>(pure Python, version-pinned)"]
        GAP["Gap analysis<br/>(coverage ≠ compliance)"]
        REP["Reports<br/>PDF + CSV"]
        AI["AI Assistant<br/>(findings-grounded only)"]
        DSA["C bridge (ctypes)<br/>session handle → libbuildcheck_dsa"]
        DB[("SQLite dev / PostgreSQL prod<br/>SQLAlchemy")]
        FS[("Uploaded .ifc files<br/>local disk / object store")]
    end
    subgraph CEngine["Compiled C library (.dll / .so)"]
        LIST["Singly linked list<br/>malloc/free per node"]
        STACK["Stack (linked-list based)<br/>push/pop/peek"]
    end
    UI --> API; TECH --> API; ADMIN --> API
    API --> AUTH & IMP & ENG & REP & AI & DSA
    IMP --> EXT --> GEO --> ENG
    ENG --> GAP; ENG --> REP; ENG --> AI
    DSA -->|ctypes| LIST & STACK
    API --> DB; IMP --> FS; EXT --> DB; ENG --> DB
```

**Reading it as a story:** a file goes in → only the needed facts come out (with receipts) → rules
judge those facts → findings + gaps + report come out. The C engine sits to the side: it demonstrates
real linked-list/stack operations on the execution trace; it never decides Pass/Fail.

### Key design decisions (and why, in beginner terms)

| # | Decision | Why |
|---|---|---|
| D1 | Rule-driven **selective** extraction, not full-model conversion | Faster, smaller DB, and honest: we only claim facts a rule actually asked for (FR-EXT-01) |
| D2 | Rules are **data (versions in DB) + one pure function each** | A new regulation = new data row, not a rewrite; pure functions are trivially unit-testable |
| D3 | Findings **snapshot** rule+model versions at run time | Editing a threshold next month must not rewrite last month's report (FR-RULE-05) |
| D4 | Compliance and coverage are **two different numbers** | "0% compliant" and "we could only check 30% of rules" are different statements (FR-GAP-01) |
| D5 | C engine behind a **session handle** (opaque pointer) | Python never touches C structs directly → far fewer crash/leak bugs via ctypes |
| D6 | SQLite → PostgreSQL by changing one URL | Local dev stays zero-install; production gets concurrent writes |
| D7 | Server-side authorization on every route | Hiding a button is not security (FR-AUTH-03/04) |
| D8 | AI assistant grounded in the assessment record only | Prevents invented clauses/thresholds (FR-AI-01) |

---

## 2. Proposed folder structure

Created incrementally per phase (see roadmap). Nothing below exists yet except `docs/`.

```
BuildingRegulationChecker/
├── docs/                           # Phase 1 (this folder)
│   ├── 01-requirements.md
│   ├── 02-architecture.md          # this file
│   ├── 03-roadmap-risks.md
│   └── ENVIRONMENT-CHECK.md
├── README.md                       # Phase 2: how to run everything
├── .gitignore  .env.example        # Phase 2 (never commit .env)
├── backend/                        # Python / FastAPI
│   ├── requirements.txt  pyproject.toml
│   ├── app/
│   │   ├── main.py                 # app factory, router mounting
│   │   ├── core/                   # config, security, errors, logging
│   │   ├── db/                     # engine/session, base
│   │   ├── models/                 # SQLAlchemy models (one file per aggregate)
│   │   ├── schemas/                # Pydantic request/response DTOs
│   │   ├── api/v1/                 # routers: auth, users, projects, models,
│   │   │                           #   extractions, regulations, rules,
│   │   │   #   assessments, findings, gaps, reports, dsa, assistant, audit
│   │   ├── services/               # business logic (authz, projects, review)
│   │   ├── ifc/                    # import validation, selective extractor,
│   │   │                           #   geometry/units, provenance types
│   │   ├── rules/                  # rule definitions + engine + registry
│   │   ├── gaps/  reports/  assistant/
│   │   └── dsa_bridge/             # ctypes wrapper (signatures, handles, free)
│   ├── migrations/                 # Alembic (from Phase 3 schema onward)
│   ├── scripts/                    # seed demo jurisdiction/rules (Phase 5)
│   └── tests/                      # unit + integration (mirror app/)
├── c-engine/                       # C: linked list + stack
│   ├── include/buildcheck_dsa.h    # public API (the ctypes contract)
│   ├── src/linked_list.c  stack.c  dsa_session.c
│   ├── tests/test_dsa.c            # standalone C test runner
│   └── Makefile / build.ps1        # gcc/cl → build/libbuildcheck_dsa.{dll,so}
├── frontend/                       # React + Vite + TS + Tailwind (Phase 7+)
│   ├── package.json  vite.config.ts  tsconfig.json
│   ├── src/
│   │   ├── main.tsx  App.tsx  router.tsx
│   │   ├── api/                    # typed client per backend module
│   │   ├── features/               # dashboard, projects, import, assessments,
│   │   │                           #   results, gaps, reports, assistant,
│   │   │   #   dsa-visualizer, pipeline, rule-trace, admin/*
│   │   ├── components/  stores/  utils/
│   │   └── index.css               # Tailwind entry
│   └── tests/
├── data/
│   ├── uploads/                    # .ifc originals (git-ignored)
│   └── fixtures/ifc/               # tiny hand-made test IFCs (committed)
└── docker-compose.yml  Dockerfile  # Phase 10 deployment (optional local PG)
```

---

## 3. Database schema & entity relationships

SQLite locally / PostgreSQL in production; SQLAlchemy + Alembic migrations. All timestamps UTC.
`*_id` = UUID primary key unless noted. Versioned tables are **append-only** (new version = new row).

```mermaid
erDiagram
    USERS ||--o{ PROJECT_MEMBERS : "member of"
    USERS ||--o{ AUDIT_LOGS : writes
    USERS ||--o{ IFC_MODELS : uploads
    ROLES ||--o{ USERS : "has"
    PROJECTS ||--o{ PROJECT_MEMBERS : has
    PROJECTS ||--o{ IFC_MODELS : contains
    PROJECTS ||--o{ MANUAL_ENTRIES : "fallback data"
    PROJECTS }o--|| JURISDICTIONS : "under"
    IFC_MODELS ||--o{ EXTRACTION_RUNS : "extracted by"
    EXTRACTION_RUNS ||--o{ EXTRACTED_ELEMENTS : produces
    EXTRACTED_ELEMENTS {
        string ifc_global_id
        string ifc_type "IfcSpace…"
        string source_path "Pset_SpaceCommon.Category…"
        float value_num  "normalized"
        string unit "m2"
        string method "quantity_set | geometry | manual"
        string warnings "JSON list"
    }
    JURISDICTIONS ||--o{ REGULATIONS : has
    REGULATIONS ||--o{ REGULATION_VERSIONS : versioned
    REGULATION_VERSIONS ||--o{ RULE_VERSIONS : contains
    RULES ||--o{ RULE_VERSIONS : versioned
    ASSESSMENTS ||--o{ FINDINGS : produces
    ASSESSMENTS }o--|| PROJECTS : "for"
    ASSESSMENTS }o--|| IFC_MODELS : "pins"
    ASSESSMENTS ||--o{ GAP_ITEMS : "also yields"
    ASSESSMENTS ||--o{ REPORTS : "exported as"
    ASSESSMENTS ||--o{ REVIEWS : "reviewed via"
    FINDINGS }o--|| RULE_VERSIONS : "judged by"
    FINDINGS }o--o{ EXTRACTED_ELEMENTS : "evidence"
```

### Tables (summary)

| Table | Purpose / key columns |
|---|---|
| `users` | email (unique), password_hash, display_name, role_id→roles, is_active, created_at |
| `roles` | name (`admin/reviewer/author/viewer`), description |
| `projects` | owner_id→users, jurisdiction_id, name, building_type, status (draft/active/archived) |
| `project_members` | project_id + user_id (unique pair), project_role (`owner/editor/viewer`) |
| `jurisdictions` | name (e.g. country/region label — **TBC by owner**), code, notes |
| `regulations` | jurisdiction_id, title, category, issuing_body |
| `regulation_versions` | regulation_id, version_label, effective_from, effective_to (nullable), source_url, source_document_hash, status (draft/verified/superseded) |
| `rules` | code (unique, e.g. `HAB-ROOM-AREA`), title, category (space/fire/accessibility/structure/…) |
| `rule_versions` | rule_id, regulation_version_id, threshold_value, threshold_unit, comparator (`>=`), required_inputs (JSON: entity+property+geometry needs), area_basis (`net/gross`), effective dates, status, `is_demo` flag |
| `ifc_models` | project_id, uploaded_by, filename, stored_path, sha256, size_bytes, ifc_schema, unit_summary (JSON), status (valid/invalid/parsed) |
| `extraction_runs` | ifc_model_id, requested_by, rule_version_ids (JSON), plan_hash, started/finished_at, status, warnings (JSON) |
| `extracted_elements` | run_id, ifc_global_id, ifc_type, name, property_path, raw_value, raw_unit, normalized_value, normalized_unit, method, confidence, warnings — **the provenance table** |
| `manual_entries` | project_id, element_ref, field, value, unit, entered_by, rationale — always `method=manual`, never merged silently |
| `assessments` | project_id, ifc_model_id, jurisdiction_id, rule_version_ids (JSON snapshot), status (draft/running/completed), run_by/at |
| `findings` | assessment_id, rule_version_id, subject_global_id, status (`pass/fail/incomplete/uncertain/not_implemented`), actual_value, threshold_value+unit, evidence (JSON → extracted_element ids), calculation_method, message |
| `gap_items` | assessment_id, category (FR-GAP-02 list), rule_version_id (nullable), severity, explanation, blocking (bool) |
| `reports` | assessment_id, kind (`pdf/csv`), storage_path, generated_by/at, limitations_text |
| `reviews` | assessment_id, reviewer_id, decision (`approve/reject/comment`), comment, decided_at |
| `audit_logs` | user_id (nullable system), action, entity_type/id, details (JSON), ip, created_at — append-only |
| `dsa_traces` | assessment_id (nullable), session_ref, operations (JSON log of real C calls + snapshots) — powers Visualizer + Trace pages; **not** a source of findings |

**Invariant examples enforced in service layer/tests:** a `finding` with `status=pass` must have ≥1
evidence row and a non-null actual value; `manual` values can never be the sole evidence for a
"extracted from IFC" claim; a `regulation_version` with `status=draft` cannot be selected for a
statutory-labelled assessment (demo rules exempt, and labelled).

---

## 4. IFC selective extraction strategy

**Beginner version:** don't read the whole book — the rule tells us which page to open.

1. **Build an extraction plan** from the selected rule versions: union of their `required_inputs`
   (e.g. `{entity: IfcSpace, property: NetFloorArea, geometry: false}`,
   `{entity: IfcSpace, geometry: area}`). Hash the plan → stored on the run (reproducible).
2. **Validate the file** (FR-IMP-02), open with IfcOpenShell, read schema + unit assignment.
3. **Query only planned selectors** (`by_type`, `by_guid`, property-set lookup) — never iterate the
   entire model into Python objects or the DB.
4. **For each matched element**, capture: GlobalId, type, name, the exact property/quantity path,
   raw value+unit, normalized value+unit, method, warnings.
5. **Spatial relationships only when a rule asks** (e.g. `IfcRelSpaceBoundary`, containment) —
   recorded as relationship provenance, absent relationship → `INCOMPLETE`, not a guess.
6. **Persist** to `extracted_elements` (+ run header). Everything else in the file is ignored.
7. **Manual fallback** goes to `manual_entries`, visibly flagged in UI/reports.

```mermaid
sequenceDiagram
    participant U as User
    participant API as FastAPI
    participant IFC as IfcOpenShell
    participant DB as DB
    U->>API: POST /models (file) + rule set
    API->>API: validate size/schema/hash
    API->>API: build extraction plan (from rules)
    API->>IFC: open, read units, query planned selectors only
    IFC-->>API: elements + property/quantity + geometry if planned
    API->>API: normalize units, attach provenance + warnings
    API->>DB: extraction_run + extracted_elements
    API-->>U: run summary (extracted N, missing M, warnings)
```

---

## 5. Geometry & unit validation strategy

- **Units:** use the IFC unit assignment (`IfcUnitAssignment` → length/area/volume). Convert to SI
  (m/m²/m³) with the factor recorded (`raw × factor = normalized`). No unit found → warning +
  `UNCERTAIN`, assumption explicitly recorded if a default is ever used.
- **Area sources (both recorded, never silently merged):**
  1. Quantity set value (e.g. `Qto_SpaceBaseQuantities.NetFloorArea`) — fast, author-supplied.
  2. Computed geometry — triangulate faces (`IfcOpenShell` geom processing), sum face areas.
  If both exist and differ by more than a configurable tolerance (default 1–2%, TBC), emit a
  warning and mark the finding `UNCERTAIN` unless the rule specifies which source wins.
- **Validity checks:** zero/negative area, empty face/body, non-manifold or open mesh where a
  closed solid is required → warning, finding not `PASS`.
- **Net vs gross:** `area_basis` is part of the rule version (FR-GEO-04); UI/report always shows it.
- **Boundary test:** value exactly equal to threshold follows the rule's comparator (`>=` passes) —
  covered by a dedicated unit test.

---

## 6. Regulation & rule-versioning architecture

```
Jurisdiction ──< Regulation ──< RegulationVersion (effective_from/to, source_url, hash, status)
                                    │
                                    └──< RuleVersion (threshold, unit, comparator,
Rule (stable code e.g. HAB-ROOM-AREA) ──    required_inputs, area_basis, is_demo)
```

- **Nothing legal is hard-coded.** A threshold exists only as a `rule_versions` row pointing at a
  `regulation_versions` row with a verified source. Code contains comparators and input needs.
- **Lifecycle:** `draft → verified → superseded`. Only `verified` versions selectable (demo rules:
  `is_demo=true`, usable in clearly-labelled demo assessments).
- **Assessment pinning:** run stores the exact `rule_version_id`s; re-running uses the same pins
  unless the user explicitly re-selects. Reports print jurisdiction + version + effective dates.
- **Demo rule:** the 6.5 m² habitable-room example from the paper is seeded as
  `is_demo=true` with a visible "demonstration rule — not a legal requirement" label everywhere.

---

## 7. C stack & linked-list integration architecture

**Beginner version:** C is fast and unforgiving (you manage memory yourself). Python is safe but
can't easily show "real" C pointers. So: C owns all memory behind a handle; Python only ever holds
an opaque number (the handle) and calls named operations. The UI paints what C *returns*.

```
Python (ctypes)                         C library
─────────────────                       ─────────
DsaSession.create()  ──► handle     ──►  bc_dsa_create()      → malloc session
session.push(v)      ─────────────────►  bc_stack_push(h,v)
session.pop()        ◄── (ok,value) ──   bc_stack_pop(h,&out)
session.snapshot()   ◄── JSON-ish ────   bc_dsa_snapshot(h, buf)  (nodes in order)
session.insert_after(...)  ──────────►   bc_list_insert_after(h, pos, v)
session.destroy()    ────────────────►   bc_dsa_destroy(h)    (frees every node)
```

- **Public header `buildcheck_dsa.h`** is the contract: every function has fixed `argtypes/restype`
  in the ctypes wrapper; mismatch = test failure, not a silent crash.
- **Data structures:** singly linked list (nodes heap-allocated, `free` on remove/clear/destroy);
  stack built on the same list (push/pop at head = O(1)) — classic and easy to trace visually.
- **Ownership rules:** C allocates, C frees. Python never frees C pointers. Every session has a
  bounded node count; destroy is called in `finally`/context-manager exit. Valgrind/ASan-equivalent
  check in CI (Linux) / manual leak test locally.
- **Thread safety (simple, explicit):** one session per request/visualizer user; a per-session lock
  in Python; no shared global C state. FastAPI is async-capable — C calls are short and synchronous,
  wrapped so they don't block the event loop harmfully at prototype scale.
- **Portability:** same C sources compile to `.dll` (MinGW-w64 `gcc` or MSVC `cl` on Windows) and
  `.so` (Linux `gcc` for Railway/Docker). Loader picks extension by `os.name`.
- **Honesty in UI:** Visualizer buttons call the API; the API calls C; the response snapshot is
  rendered verbatim (node order, values, operation log). Disconnect C library → visualizer shows
  "engine unavailable", never fake nodes.

---

## 8. API module design (`/api/v1`, OpenAPI via FastAPI)

| Module | Routes (summary) | Notes |
|---|---|---|
| `auth` | `POST /auth/register`, `POST /auth/login`, `GET /auth/me` | JWT bearer; hashing in `core/security` |
| `users` (admin) | `GET/POST/PATCH /users`, role assignment | Admin role only |
| `projects` | CRUD `/projects`, `POST/GET/DELETE /projects/{id}/members` | Project-scoped authz (FR-AUTH-04) |
| `models` | `POST /projects/{id}/models` (upload), `GET …/models`, `GET …/models/{id}` | Validation + hash + schema |
| `extractions` | `POST /models/{id}/extractions` (plan from rules), `GET …/extractions/{run}` | Provenance listing |
| `regulations` | CRUD jurisdictions/regulations/versions; `GET /regulations/verified` | Admin manages; all read |
| `rules` | CRUD rules + versions; `GET /rules?jurisdiction=` | Version lifecycle endpoints |
| `assessments` | `POST /projects/{id}/assessments`, `GET …/{id}`, `POST …/{id}/run`, `GET …/{id}/findings`, `GET …/{id}/gaps` | Run = extract→evaluate→gaps |
| `reports` | `POST …/assessments/{id}/reports {kind}`, `GET /reports/{id}/download` | PDF/CSV + limitations footer |
| `reviews` | `POST …/assessments/{id}/reviews`, `GET /reviews/pending` (reviewer inbox) | Approval workflow |
| `dsa` | `POST /dsa/sessions`, `POST /dsa/sessions/{id}/operations`, `GET …/snapshot`, `DELETE …/{id}` | Proxies real C calls |
| `assistant` | `POST /assessments/{id}/assistant/ask` | Grounded answers + citations |
| `audit` (admin) | `GET /audit-logs` | Append-only |

Conventions: Pydantic schemas in/out (never expose ORM objects directly); consistent error envelope
`{detail, code}`; pagination on list endpoints; every mutating route writes an audit row.

---

## 9. Security & user-role design

| Role | Can do |
|---|---|
| `admin` | Everything + user management, regulation/rule versions, settings |
| `reviewer` | Read projects they're member of; approve/reject assessments; view audit for those projects |
| `author` | Create/edit own projects, upload models, run assessments, generate reports |
| `viewer` | Read-only on shared projects |

- **Passwords:** Argon2id (fallback bcrypt via `passlib`/`pwdlib`); never stored/logged in plaintext.
- **JWT:** short-lived access token (e.g. 15–60 min, TBC), secret from env only; `Authorization: Bearer`.
- **Authorization:** FastAPI dependencies resolve user → check global role → check project membership
  for every project-scoped route. Frontend hiding is cosmetic only.
- **Uploads:** size cap, extension + header/schema validation, stored outside web root, served by
  download endpoint with authz check (never static-serve user uploads).
- **Audit:** append-only table; no update/delete endpoints.
- **Config:** `.env` (git-ignored) + committed `.env.example` with placeholders only.

---

## 10. Testing strategy

| Layer | What | Tools |
|---|---|---|
| C unit | push/pop order, insert/delete, search hit/miss, empty-pop error, clear/destroy frees (no leak crash) | `test_dsa.c` + assert runner |
| Python unit | extractor on tiny fixture IFCs; unit conversion; each demo rule incl. **boundary = threshold**; missing data → `INCOMPLETE` (never Pass); geometry disagreement → `UNCERTAIN` | pytest |
| API integration | auth flow, RBAC/project-scope denials, upload→extract→run→findings→report happy path + rejection paths | FastAPI TestClient + test DB |
| ctypes contract | every header function has matching signature; create→ops→destroy smoke test; double-destroy is a clean error | pytest + the C test binary |
| Frontend | component smoke tests; visualizer renders backend snapshot verbatim (mock API) | Vitest (Phase 7+) |
| Manual/BIM | 1–2 realistic sample IFCs supplied by owner; results cross-checked by hand/provenance view | checklist in Phase 6 |

**Rule of the project:** a feature is "done" only when its test exists and passes. No fabricated results.
