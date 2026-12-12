"""BUILD-CHECK FastAPI application entry point (Phase 2 scaffolding).

Run from the project root with the project venv interpreter, e.g.:
    .venv\\Scripts\\python.exe -m uvicorn app.main:app --app-dir backend --reload --port 8000
"""

from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware

from app.api.v1.router import api_router
from app.core.config import get_settings
from app.schemas.health import HealthResponse


def create_app() -> FastAPI:
    settings = get_settings()
    app = FastAPI(title=settings.app_name, version=settings.app_version)

    app.add_middleware(
        CORSMiddleware,
        allow_origins=settings.cors_origin_list,
        allow_credentials=True,
        allow_methods=["*"],
        allow_headers=["*"],
    )

    # Versioned API prefix, e.g. GET /api/v1/health
    app.include_router(api_router, prefix="/api/v1")

    # Unprefixed convenience health route, e.g. GET /health
    @app.get("/health", response_model=HealthResponse, summary="Health check")
    def health_root() -> HealthResponse:
        return HealthResponse(
            app=settings.app_name,
            status="ok",
            version=settings.app_version,
        )

    return app


app = create_app()
