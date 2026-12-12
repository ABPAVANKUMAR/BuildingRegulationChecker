import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'
import { BrowserRouter, Route, Routes } from 'react-router-dom'

import './index.css'
import App from './App.tsx'

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <BrowserRouter>
      <Routes>
        <Route path="/" element={<App />} />
        <Route
          path="*"
          element={
            <main className="min-h-screen bg-slate-50 px-6 py-16 text-slate-900">
              <h1 className="text-2xl font-bold">Page not found</h1>
              <p className="mt-2 text-slate-600">
                This route does not exist yet — application screens arrive in later phases.
              </p>
            </main>
          }
        />
      </Routes>
    </BrowserRouter>
  </StrictMode>,
)
