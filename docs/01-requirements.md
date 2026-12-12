# BUILD-CHECK — Phase 1: Requirements Document

> **Status:** Phase 1 only. No frontend/backend/C code has been written.
> **Inspired by:** "Developing a Linked-Data-Based Framework for Regulation Compliance Checking in Architectural Design" (IEEE).
> **Date:** 2026-12-12 · **Project folder:** `BuildingRegulationChecker`

---

## 1. What BUILD-CHECK is (in plain language)

BUILD-CHECK does **not** redesign a building and does **not** approve it legally.

Think of it like a careful examiner:

1. A designer uploads a 3D building model (an **IFC file** — the standard format for CAD/BIM models).
2. BUILD-CHECK looks **only** for the facts the chosen rules need — e.g. "what is the floor area of
   Room 101?" — and records exactly *where* that fact came from in the model.
3. It checks those facts against a versioned library of building rules (e.g. "a habitable room must
   be at least X m²" — the exact X depends on a verified source, never invented).
4. It reports, per rule: **Pass / Fail / Cannot be checked (missing or uncertain data)** — never
   "Pass" just because data is missing.
5. It also reports separately what *the software itself* cannot check yet (the **Compliance Gap
   Analysis**) — e.g. "fire-safety checks are not implemented in this prototype."
6. It produces traceable PDF/CSV reports: every number can be traced back to an IFC entity, a unit,
   a rule version, and a reviewer.

A second, purely educational part is the **DSA Visualizer**: a real linked-list/stack engine written
in C, called from Python, so a marker can see genuine C data-structure operations — not animations
faked in JavaScript.

---

## 2. Stakeholders

| Stakeholder | What they need |
|---|---|
| Designer / Engineer (author) | Upload model, fix data, run assessment, download report |
| Reviewer / Approver | See evidence + provenance, approve/reject, sign off professionally |
| Administrator | Manage users, jurisdictions, regulation sources, rule versions |
| Marker / Examiner (academic) | See the C engine, extraction pipeline, rule trace working for real |
| End user (normal, non-technical) | Dashboard, projects, results, reports — **no DSA jargon in primary navigation** |

---

## 3. Functional requirements

IDs are referenced by the roadmap (`docs/03-roadmap-risks.md`) so every future feature traces back here.

### 3.1 Authentication & users
| ID | Requirement | Priority |
|---|---|---|
| FR-AUTH-01 | Register / log in with email + password; passwords stored only as a strong hash (Argon2id preferred, bcrypt acceptable) | Must |
| FR-AUTH-02 | JWT access tokens (short-lived) guard all non-public API routes | Must |
| FR-AUTH-03 | Roles: `Admin`, `Reviewer`, `Author` (designer/engineer), `Viewer`. Permissions checked on the **server**, never only in the UI | Must |
| FR-AUTH-04 | Project-level permissions: a user may only access projects they own or are members of (with a role: owner/editor/viewer) | Must |
| FR-AUTH-05 | Append-only audit log: login, upload, extraction, assessment run, rule change, approval, report download | Must |

### 3.2 Projects & IFC import
| ID | Requirement |
|---|---|
| FR-PRJ-01 | CRUD projects; each project has jurisdiction, building type, name, status |
| FR-IMP-01 | Upload IFC file (`.ifc`); store original file + metadata (filename, size, SHA-256 hash, uploaded by/at, IFC schema e.g. IFC4/IFC2x3) |
| FR-IMP-02 | Validate before parsing: extension, non-empty, size limit, parseable header, supported schema version. On failure: clear error, **no silent partial import** |
| FR-IMP-03 | A model can have multiple versions; an assessment always pins one exact model version |
| FR-IMP-04 | Manual data entry is allowed **only** as an explicitly-labelled fallback (e.g. a dimension typed by a user) and must never be presented as "extracted from IFC" |

### 3.3 Selective IFC extraction (core principle)
| ID | Requirement |
|---|---|
| FR-EXT-01 | Extraction is **rule-driven**: only entities/attributes/geometry needed by the selected rules are extracted. The full model is not dumped into the database |
| FR-EXT-02 | Every extracted value carries **provenance**: IFC `GlobalId`, entity type (`IfcSpace`…), attribute/property path, source unit, normalized value+unit, extraction method, warnings |
| FR-EXT-03 | Missing/ambiguous values produce warnings and a "cannot be checked" state — never a default value silently substituted |
| FR-EXT-04 | Extraction is re-runnable and deterministic for the same file + same rule set; runs are logged (who/when/plan hash) |

### 3.4 Geometry & units
| ID | Requirement |
|---|---|
| FR-GEO-01 | Read the model's length/area/volume units from the IFC unit assignment; normalize everything to SI (m, m², m³) and record the conversion |
| FR-GEO-02 | Support two area sources, clearly distinguished in provenance: (a) IFC quantity sets (e.g. `NetFloorArea`), (b) computed geometry (triangulated faces via IfcOpenShell). If they disagree beyond a tolerance, warn — do not pick silently |
| FR-GEO-03 | Detect invalid geometry (no faces, open mesh, zero/negative area) → finding becomes `UNCERTAIN`/incomplete with reason |
| FR-GEO-04 | Net vs gross area must be an explicit rule parameter, never assumed |

### 3.5 Regulation library & rule engine
| ID | Requirement |
|---|---|
| FR-REG-01 | Jurisdictions → Regulation documents → **versions** (effective-from/to dates, verified source URL/document, source hash). A rule threshold lives on a version, never hard-coded in code without a source |
| FR-REG-02 | Each rule declares: what it needs (entity type, property, geometry), threshold + unit, comparison, severity/category (e.g. space standards, fire safety, accessibility, structure) |
| FR-REG-03 | Rules are **modular**: adding a rule = new rule definition + extractor needs, no engine rewrite |
| FR-RULE-01 | An assessment run evaluates each selected rule against extracted data and emits a finding: `PASS / FAIL / INCOMPLETE (missing data) / UNCERTAIN (bad geometry/value) / NOT_IMPLEMENTED` |
| FR-RULE-02 | Every finding stores evidence: extracted value(s), threshold, rule version used, jurisdiction, calculation method, provenance IDs |
| FR-RULE-03 | Missing data is **never** `PASS`. One passing rule is **never** displayed as "the building is compliant" — the overall result is an aggregate with explicit incompleteness |
| FR-RULE-04 | The paper's 6.5 m² habitable-room example is labelled a **demonstration rule**, not a legal requirement, wherever it appears |
| FR-RULE-05 | Assessments snapshot the exact rule/model versions used, so a later rule edit never rewrites history |

### 3.6 Compliance Gap Analysis
| ID | Requirement |
|---|---|
| FR-GAP-01 | Two separate views that must never be merged into one score: (1) **building findings** (Pass/Fail/Incomplete per rule), (2) **implementation coverage** (what the prototype cannot check) |
| FR-GAP-02 | Gap items tracked by category: missing building info, unimplemented checks, unsupported regulation sources, uncertain values, geometry errors, missing spatial relationships, fire safety not implemented, accessibility not implemented, structural not implemented, professional verification required |
| FR-GAP-03 | Coverage is shown as "X of Y selected rules were actually checkable" — clearly distinct from building compliance % |

### 3.7 C DSA engine & visualizer (educational subsystem)
| ID | Requirement |
|---|---|
| FR-DSA-01 | Real linked-list and stack operations implemented in C with dynamic allocation |
| FR-DSA-02 | Python calls the compiled C library via `ctypes` only (opaque session handle, explicit signatures, C owns memory, Python frees via C) |
| FR-DSA-03 | The visualizer renders **only** snapshots returned by the backend after real C calls (push/pop/insert/delete/search/traverse). No client-side fake state |
| FR-DSA-04 | The C engine processes assessment execution traces/traversal order as demonstration data; it does **not** replace the Python rule engine |

### 3.8 Reports, review, AI assistant
| ID | Requirement |
|---|---|
| FR-REP-01 | PDF assessment report + CSV export of findings; every report states limitations and "not a statutory approval / legal certificate" |
| FR-REP-02 | Review workflow: Author submits → Reviewer approves/rejects with comment → recorded in audit log. Professional verification is a supported step, blockable-release style |
| FR-AI-01 | AI Assistant answers questions **only from** the assessment's own findings, rule sources and gaps; it must cite the finding/rule it refers to and say "I don't know / not in the data" rather than inventing clauses. No invented thresholds |
| FR-AI-02 | Assistant never presents itself as the approving authority |

### 3.9 UI navigation (as specified)
- **Primary:** Dashboard · My Projects · Import Building Model · New Assessment · Compliance Results · Compliance Gap Analysis · Reports · AI Assistant
- **Technical Demonstration:** DSA Visualizer · Extraction Pipeline · Rule Execution Trace
- **Administration:** Regulation Library · Rule Management · Review and Approvals · User Management · Settings

---

## 4. Non-functional requirements

| ID | Requirement |
|---|---|
| NFR-01 **Traceability** | Any number in a report → rule version → source → IFC entity + attribute + unit + method, in ≤3 clicks |
| NFR-02 **Safety honesty** | No invented legal thresholds; missing data ≠ Pass; demo rules labelled; limitations printed on every report |
| NFR-03 **Determinism** | Same model version + same rule versions + same code → identical findings |
| NFR-04 **Performance** | Selective extraction only; a typical small IFC (<50 MB) uploads and extracts in seconds; no full-model vertex dump to the DB |
| NFR-05 **Portability** | SQLite locally, PostgreSQL in production via one SQLAlchemy URL change; C library builds as `.dll` (Windows dev) and `.so` (Linux deploy) |
| NFR-06 **Security** | Hashed passwords, short-expiry JWTs, server-side RBAC + project-scoped authz, upload size/type limits, no secrets in repo (env vars) |
| NFR-07 **Testability** | Every rule, extractor, and C function has an automated test run before merge; boundary cases (value exactly at threshold) covered |
| NFR-08 **Maintainability** | Small modules, rule = data + one function; beginner-readable comments at decision points |
| NFR-09 **Usability** | Normal users never see DSA jargon in primary navigation; technical pages are clearly separated |

---

## 5. Out of scope for the prototype (explicitly)

- Statutory/legal certification of any building; structural calculations; fire-engineering simulation.
- Full IFC authoring/editing, 3D model viewer beyond what extraction needs, federated models.
- Jurisdictions/regulations not confirmed by the project owner (see `docs/03-roadmap-risks.md` — unresolved questions).
- Multi-building portfolio analytics.

---

## 6. Glossary (beginner-friendly)

- **IFC** — an open file format for building models; think of it as a structured parts list + geometry.
- **GlobalId** — the permanent ID of one thing (e.g. one room) inside an IFC file.
- **Rule** — one checkable sentence, e.g. "Room floor area ≥ threshold", plus where the threshold legally comes from.
- **Finding** — the outcome of running one rule on one extracted value.
- **Provenance** — "where did this number come from?" — recorded for every extracted value.
- **Gap Analysis** — a list of what *could not* be checked, kept separate from what *failed*.
- **ctypes** — Python's built-in way to call functions in a compiled C library.
