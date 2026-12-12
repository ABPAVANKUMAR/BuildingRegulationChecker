"""Response schemas (Phase 2: health only)."""

from pydantic import BaseModel


class HealthResponse(BaseModel):
    app: str
    status: str
    version: str
