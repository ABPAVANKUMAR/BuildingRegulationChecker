"""Core package: configuration and (in later phases) security/logging."""

from app.core.config import Settings, get_settings

__all__ = ["Settings", "get_settings"]
