import { useEffect, useState } from "react";
import { motion } from "framer-motion";
import { Activity, Building2, CheckCircle2, Loader2, XCircle } from "lucide-react";

import { getHealth, type HealthResponse } from "./api/client";

type HealthState =
  | { kind: "loading" }
  | { kind: "ok"; data: HealthResponse }
  | { kind: "error"; message: string };

/**
 * Phase 2 minimal shell: landing page + live backend health check.
 * Dashboard/projects/results screens arrive in later phases.
 */
export default function App() {
  const [health, setHealth] = useState<HealthState>({ kind: "loading" });

  useEffect(() => {
    let cancelled = false;
    getHealth()
      .then((data) => {
        if (!cancelled) setHealth({ kind: "ok", data });
      })
      .catch((error: unknown) => {
        if (!cancelled) {
          setHealth({
            kind: "error",
            message:
              error instanceof Error
                ? error.message
                : "Could not reach the backend. Is it running on port 8000?",
          });
        }
      });
    return () => {
      cancelled = true;
    };
  }, []);

  return (
    <main className="min-h-screen bg-slate-50 text-slate-900">
      <div className="mx-auto max-w-3xl px-6 py-16">
        <motion.div
          initial={{ opacity: 0, y: 12 }}
          animate={{ opacity: 1, y: 0 }}
          transition={{ duration: 0.4 }}
        >
          <div className="flex items-center gap-3">
            <Building2 className="h-10 w-10 text-emerald-600" aria-hidden />
            <h1 className="text-4xl font-bold tracking-tight">BUILD-CHECK</h1>
          </div>
          <p className="mt-4 text-lg text-slate-600">
            BIM-based building regulation compliance checking — Phase 2 scaffolding.
          </p>
          <p className="mt-2 text-slate-500">
            This is an empty application shell. IFC import, compliance rules, the C DSA
            engine and the AI assistant are not implemented yet (see{" "}
            <code className="rounded bg-slate-100 px-1">docs/03-roadmap-risks.md</code>).
          </p>
        </motion.div>

        <section className="mt-10 rounded-xl border border-slate-200 bg-white p-6 shadow-sm">
          <div className="flex items-center gap-2">
            <Activity className="h-5 w-5 text-slate-500" aria-hidden />
            <h2 className="text-lg font-semibold">Backend connection test</h2>
          </div>
          <p className="mt-1 text-sm text-slate-500">
            Calls <code className="rounded bg-slate-100 px-1">GET /api/v1/health</code> on
            the FastAPI backend via Axios.
          </p>
          <div className="mt-4" role="status">
            {health.kind === "loading" && (
              <span className="inline-flex items-center gap-2 text-slate-600">
                <Loader2 className="h-5 w-5 animate-spin" aria-hidden /> Checking…
              </span>
            )}
            {health.kind === "ok" && (
              <span className="inline-flex items-center gap-2 text-emerald-700">
                <CheckCircle2 className="h-5 w-5" aria-hidden />
                Connected — {health.data.app} · status: {health.data.status} · version:{" "}
                {health.data.version}
              </span>
            )}
            {health.kind === "error" && (
              <span className="inline-flex items-center gap-2 text-red-600">
                <XCircle className="h-5 w-5 shrink-0" aria-hidden />
                Backend unreachable ({health.message}). Start it with the command in the
                project README.
              </span>
            )}
          </div>
        </section>
      </div>
    </main>
  );
}
