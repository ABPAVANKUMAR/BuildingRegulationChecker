"""Core configuration, loaded from environment variables (see .env.example)."""

from functools import lru_cache
from pathlib import Path

from pydantic_settings import BaseSettings, SettingsConfigDict

# Project root is two levels above backend/app/core/ -> backend/ -> root.
PROJECT_ROOT = Path(__file__).resolve().parents[3]


class Settings(BaseSettings):
    """Application settings. Every value can be overridden by an env var."""

    app_name: str = "BUILD-CHECK"
    app_version: str = "0.1.0"
    environment: str = "development"
    debug: bool = True

    # SQLAlchemy database URL. SQLite locally; switch to PostgreSQL in production
    # (e.g. postgresql+psycopg://user:pass@host:5432/buildcheck) with no code change.
    database_url: str = "sqlite:///./buildcheck.db"

    # Comma-separated list of allowed browser origins for CORS (dev frontend).
    cors_origins: str = "http://localhost:5173,http://127.0.0.1:5173"

    host: str = "127.0.0.1"
    port: int = 8000

    model_config = SettingsConfigDict(
        env_file=str(PROJECT_ROOT / ".env"),
        env_file_encoding="utf-8",
        extra="ignore",
    )

    @property
    def cors_origin_list(self) -> list[str]:
        return [origin.strip() for origin in self.cors_origins.split(",") if origin.strip()]


@lru_cache(maxsize=1)
def get_settings() -> Settings:
    return Settings()
