"""Database configuration placeholder (Phase 2).

Creates a SQLAlchemy engine from settings and exposes a session factory plus a
FastAPI dependency. No tables/models yet — those arrive in Phase 3.
"""

from collections.abc import Generator

from sqlalchemy import create_engine
from sqlalchemy.orm import DeclarativeBase, Session, sessionmaker

from app.core.config import get_settings

settings = get_settings()

# SQLite needs check_same_thread=False when used from multiple threads (FastAPI).
connect_args = (
    {"check_same_thread": False} if settings.database_url.startswith("sqlite") else {}
)

engine = create_engine(settings.database_url, connect_args=connect_args)
SessionLocal = sessionmaker(autocommit=False, autoflush=False, bind=engine)


class Base(DeclarativeBase):
    """Declarative base for future ORM models (Phase 3+)."""


def get_db() -> Generator[Session, None, None]:
    """FastAPI dependency yielding a DB session and always closing it."""
    db = SessionLocal()
    try:
        yield db
    finally:
        db.close()
