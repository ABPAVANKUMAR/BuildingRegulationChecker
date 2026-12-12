"""Phase 2 smoke tests: health endpoints only. No business logic yet."""

from fastapi.testclient import TestClient

from app.main import app

client = TestClient(app)


def test_health_root() -> None:
    response = client.get("/health")
    assert response.status_code == 200
    data = response.json()
    assert data["app"] == "BUILD-CHECK"
    assert data["status"] == "ok"
    assert data["version"]


def test_health_api_v1() -> None:
    response = client.get("/api/v1/health")
    assert response.status_code == 200
    data = response.json()
    assert data == {"app": "BUILD-CHECK", "status": "ok", "version": data["version"]}
