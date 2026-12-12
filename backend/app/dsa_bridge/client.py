"""Python ctypes bridge to the BUILD-CHECK C DSA engine (Phase 3).

Contract: every signature below mirrors c-engine/include/buildcheck_dsa.h
exactly (see that header for ownership/lifetime rules). Python only ever
holds opaque handles (void*); C owns all heap memory and frees it in the
matching *_destroy() calls. Internal C node structs are never accessed.

Library location: $BUILDCHECK_DSA_LIB if set, otherwise
c-engine/build/buildcheck_dsa.dll (Windows) or
c-engine/build/libbuildcheck_dsa.so (other platforms) relative to the
project root. Build it with c-engine/build.ps1 (Windows) or the Makefile
in c-engine/ (Linux). NOTE: a Windows .dll will not load on Linux and
vice versa — build per platform.
"""

from __future__ import annotations

import ctypes
import os
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

# ---------------------------------------------------------------------------
# C contract constants (must match buildcheck_dsa.h)
# ---------------------------------------------------------------------------

BC_OK = 0
BC_ERR_NULL_HANDLE = 1
BC_ERR_INVALID_ARGUMENT = 2
BC_ERR_DUPLICATE_ID = 3
BC_ERR_NOT_FOUND = 4
BC_ERR_NOMEM = 5
BC_ERR_STACK_UNDERFLOW = 6

BC_COMPONENT_TYPE_MAX = 32
BC_COMPONENT_NAME_MAX = 128
BC_COMPONENT_SOURCE_MAX = 64

STATUS_NAMES = {
    BC_OK: "BC_OK",
    BC_ERR_NULL_HANDLE: "BC_ERR_NULL_HANDLE",
    BC_ERR_INVALID_ARGUMENT: "BC_ERR_INVALID_ARGUMENT",
    BC_ERR_DUPLICATE_ID: "BC_ERR_DUPLICATE_ID",
    BC_ERR_NOT_FOUND: "BC_ERR_NOT_FOUND",
    BC_ERR_NOMEM: "BC_ERR_NOMEM",
    BC_ERR_STACK_UNDERFLOW: "BC_ERR_STACK_UNDERFLOW",
}


class DsaError(RuntimeError):
    """A C engine call returned a non-OK status."""

    def __init__(self, status: int, operation: str) -> None:
        self.status = status
        self.operation = operation
        name = STATUS_NAMES.get(status, f"UNKNOWN({status})")
        super().__init__(f"{operation} failed: {name} ({status})")


class DsaInvalidArgumentError(DsaError):
    pass


class DsaDuplicateIdError(DsaError):
    pass


class DsaNotFoundError(DsaError):
    pass


class DsaStackUnderflowError(DsaError):
    pass


class DsaOutOfMemoryError(DsaError):
    pass


_STATUS_TO_EXCEPTION = {
    BC_ERR_NULL_HANDLE: DsaError,
    BC_ERR_INVALID_ARGUMENT: DsaInvalidArgumentError,
    BC_ERR_DUPLICATE_ID: DsaDuplicateIdError,
    BC_ERR_NOT_FOUND: DsaNotFoundError,
    BC_ERR_NOMEM: DsaOutOfMemoryError,
    BC_ERR_STACK_UNDERFLOW: DsaStackUnderflowError,
}


def _check(status: int, operation: str) -> None:
    if status != BC_OK:
        exc_type = _STATUS_TO_EXCEPTION.get(status, DsaError)
        raise exc_type(status, operation)


class DsaLibraryUnavailableError(RuntimeError):
    """The C shared library could not be found or loaded."""


# ---------------------------------------------------------------------------
# C component snapshot struct (value copy; mirrors bc_component_t in C)
# ---------------------------------------------------------------------------


class _CComponent(ctypes.Structure):
    _fields_ = [
        ("id", ctypes.c_int64),
        ("type", ctypes.c_char * BC_COMPONENT_TYPE_MAX),
        ("name", ctypes.c_char * BC_COMPONENT_NAME_MAX),
        ("area", ctypes.c_double),
        ("has_area", ctypes.c_int),
        ("height", ctypes.c_double),
        ("has_height", ctypes.c_int),
        ("source", ctypes.c_char * BC_COMPONENT_SOURCE_MAX),
    ]


@dataclass(frozen=True)
class Component:
    """One normalized building component (Python-side view).

    area/height are None when the dimension is absent — dimensions are
    optional and must never be invented. Encoded to flags at the C boundary.
    """

    id: int
    type: str
    name: str
    source: str
    area: float | None = None
    height: float | None = None


def _decode(raw: bytes) -> str:
    return raw.decode("utf-8", errors="replace")


def _to_component(c: _CComponent) -> Component:
    return Component(
        id=int(c.id),
        type=_decode(c.type),
        name=_decode(c.name),
        source=_decode(c.source),
        area=float(c.area) if c.has_area else None,
        height=float(c.height) if c.has_height else None,
    )


def _encode(text: str) -> bytes:
    # Length limits are enforced by C (strlen over bytes); overlong input
    # comes back as BC_ERR_INVALID_ARGUMENT rather than being truncated.
    return text.encode("utf-8")


# ---------------------------------------------------------------------------
# Library loading + signatures
# ---------------------------------------------------------------------------

PROJECT_ROOT = Path(__file__).resolve().parents[3]


def default_library_path() -> Path:
    suffix = ".dll" if os.name == "nt" else ".so"
    name = "buildcheck_dsa" + suffix if os.name == "nt" else "libbuildcheck_dsa" + suffix
    return PROJECT_ROOT / "c-engine" / "build" / name


@lru_cache(maxsize=1)
def load_library(path: str | None = None) -> ctypes.CDLL:
    """Load the C library once and pin every function signature (the contract)."""
    lib_path = Path(path) if path else Path(os.environ.get("BUILDCHECK_DSA_LIB", "") or default_library_path())
    if not lib_path.is_file():
        raise DsaLibraryUnavailableError(
            f"C library not found at {lib_path}. Build it first "
            f"(Windows: powershell -ExecutionPolicy Bypass -File .\\c-engine\\build.ps1; "
            f"Linux: make -C c-engine)."
        )
    try:
        lib = ctypes.CDLL(str(lib_path))
    except OSError as exc:
        raise DsaLibraryUnavailableError(
            f"Could not load C library at {lib_path}: {exc}. "
            "On Windows, Smart App Control may block unsigned DLLs; "
            "see c-engine/README.md."
        ) from exc

    vp = ctypes.c_void_p
    i64 = ctypes.c_int64
    sz = ctypes.c_size_t
    comp_p = ctypes.POINTER(_CComponent)
    i64_p = ctypes.POINTER(i64)

    # Linked list
    lib.bc_list_create.restype = vp
    lib.bc_list_create.argtypes = []
    lib.bc_list_destroy.restype = None
    lib.bc_list_destroy.argtypes = [vp]
    lib.bc_list_insert.restype = ctypes.c_int
    lib.bc_list_insert.argtypes = [vp, i64, ctypes.c_char_p, ctypes.c_char_p,
                                   ctypes.c_double, ctypes.c_int,
                                   ctypes.c_double, ctypes.c_int, ctypes.c_char_p]
    lib.bc_list_search.restype = ctypes.c_int
    lib.bc_list_search.argtypes = [vp, i64, comp_p]
    lib.bc_list_update.restype = ctypes.c_int
    lib.bc_list_update.argtypes = lib.bc_list_insert.argtypes
    lib.bc_list_delete.restype = ctypes.c_int
    lib.bc_list_delete.argtypes = [vp, i64]
    lib.bc_list_count.restype = ctypes.c_int
    lib.bc_list_count.argtypes = [vp, ctypes.POINTER(sz)]
    lib.bc_list_snapshot.restype = ctypes.c_int
    lib.bc_list_snapshot.argtypes = [vp, comp_p, sz, ctypes.POINTER(sz)]

    # Stack
    lib.bc_stack_create.restype = vp
    lib.bc_stack_create.argtypes = []
    lib.bc_stack_destroy.restype = None
    lib.bc_stack_destroy.argtypes = [vp]
    lib.bc_stack_push.restype = ctypes.c_int
    lib.bc_stack_push.argtypes = [vp, i64]
    lib.bc_stack_pop.restype = ctypes.c_int
    lib.bc_stack_pop.argtypes = [vp, i64_p]
    lib.bc_stack_peek.restype = ctypes.c_int
    lib.bc_stack_peek.argtypes = [vp, i64_p]
    lib.bc_stack_size.restype = ctypes.c_int
    lib.bc_stack_size.argtypes = [vp, ctypes.POINTER(sz)]
    lib.bc_stack_is_empty.restype = ctypes.c_int
    lib.bc_stack_is_empty.argtypes = [vp, ctypes.POINTER(ctypes.c_int)]
    lib.bc_stack_snapshot.restype = ctypes.c_int
    lib.bc_stack_snapshot.argtypes = [vp, i64_p, sz, ctypes.POINTER(sz)]
    lib.bc_stack_clear.restype = ctypes.c_int
    lib.bc_stack_clear.argtypes = [vp]

    return lib


# ---------------------------------------------------------------------------
# Linked list handle
# ---------------------------------------------------------------------------


class ComponentList:
    """Handle to a C linked list of components. Use as a context manager.

    destroy() is idempotent; using the list after destroy raises RuntimeError
    on the Python side before any C call is made.
    """

    def __init__(self, lib: ctypes.CDLL | None = None) -> None:
        self._lib = lib if lib is not None else load_library()
        self._handle = self._lib.bc_list_create()
        if not self._handle:
            raise DsaOutOfMemoryError(BC_ERR_NOMEM, "bc_list_create")

    # -- lifecycle ---------------------------------------------------------
    def destroy(self) -> None:
        if self._handle is not None:
            self._lib.bc_list_destroy(self._handle)
            self._handle = None

    close = destroy

    def __enter__(self) -> "ComponentList":
        self._ensure_alive()
        return self

    def __exit__(self, *exc_info: object) -> None:
        self.destroy()

    def __del__(self) -> None:  # best effort; explicit destroy() preferred
        try:
            self.destroy()
        except Exception:
            pass

    def _ensure_alive(self) -> None:
        if self._handle is None:
            raise RuntimeError("ComponentList already destroyed")

    # -- operations --------------------------------------------------------
    def insert(self, component: Component) -> None:
        self._ensure_alive()
        status = self._lib.bc_list_insert(
            self._handle,
            int(component.id),
            _encode(component.type),
            _encode(component.name),
            float(component.area) if component.area is not None else 0.0,
            1 if component.area is not None else 0,
            float(component.height) if component.height is not None else 0.0,
            1 if component.height is not None else 0,
            _encode(component.source),
        )
        _check(status, "bc_list_insert")

    def search(self, component_id: int) -> Component:
        self._ensure_alive()
        out = _CComponent()
        status = self._lib.bc_list_search(self._handle, int(component_id), ctypes.byref(out))
        _check(status, "bc_list_search")
        return _to_component(out)

    def update(
        self,
        component_id: int,
        *,
        type: str | None = None,
        name: str | None = None,
        area: float | None = None,
        height: float | None = None,
        source: str | None = None,
        clear_area: bool = False,
        clear_height: bool = False,
    ) -> Component:
        """Merge-update: omitted/None fields keep their current values.

        Pass clear_area/clear_height=True to remove a dimension entirely.
        Supplying both a value and its clear flag is a ValueError.
        Returns the updated component.
        """
        if clear_area and area is not None:
            raise ValueError("area and clear_area are mutually exclusive")
        if clear_height and height is not None:
            raise ValueError("height and clear_height are mutually exclusive")
        current = self.search(component_id)  # raises DsaNotFoundError if absent
        merged = Component(
            id=current.id,
            type=type if type is not None else current.type,
            name=name if name is not None else current.name,
            source=source if source is not None else current.source,
            area=None if clear_area else (area if area is not None else current.area),
            height=None if clear_height else (height if height is not None else current.height),
        )
        # C update replaces dimensions per has_* flags; strings are all
        # non-NULL here, so every field is (re)set atomically by C after
        # validation. This handle is alive: search() above checked it.
        status = self._lib.bc_list_update(
            self._handle,
            int(merged.id),
            _encode(merged.type),
            _encode(merged.name),
            float(merged.area) if merged.area is not None else 0.0,
            1 if merged.area is not None else 0,
            float(merged.height) if merged.height is not None else 0.0,
            1 if merged.height is not None else 0,
            _encode(merged.source),
        )
        _check(status, "bc_list_update")
        return merged

    def delete(self, component_id: int) -> None:
        self._ensure_alive()
        status = self._lib.bc_list_delete(self._handle, int(component_id))
        _check(status, "bc_list_delete")

    def count(self) -> int:
        self._ensure_alive()
        out = ctypes.c_size_t(0)
        status = self._lib.bc_list_count(self._handle, ctypes.byref(out))
        _check(status, "bc_list_count")
        return int(out.value)

    def snapshot(self, limit: int | None = None) -> list[Component]:
        """All components in insertion order (optionally capped at `limit`)."""
        self._ensure_alive()
        total = ctypes.c_size_t(0)
        _check(self._lib.bc_list_snapshot(self._handle, None, 0, ctypes.byref(total)),
               "bc_list_snapshot")
        count = int(total.value)
        take = count if limit is None else max(0, min(limit, count))
        if take == 0:
            return []
        buffer = (_CComponent * take)()
        total2 = ctypes.c_size_t(0)
        _check(self._lib.bc_list_snapshot(self._handle, buffer, take, ctypes.byref(total2)),
               "bc_list_snapshot")
        return [_to_component(buffer[i]) for i in range(take)]

    def __len__(self) -> int:
        return self.count()

    def __contains__(self, component_id: int) -> bool:
        try:
            self.search(component_id)
            return True
        except DsaNotFoundError:
            return False

    def __iter__(self):
        return iter(self.snapshot())


# ---------------------------------------------------------------------------
# Stack handle
# ---------------------------------------------------------------------------


class ComponentStack:
    """Handle to a C stack of component IDs (LIFO). Context-manager friendly."""

    def __init__(self, lib: ctypes.CDLL | None = None) -> None:
        self._lib = lib if lib is not None else load_library()
        self._handle = self._lib.bc_stack_create()
        if not self._handle:
            raise DsaOutOfMemoryError(BC_ERR_NOMEM, "bc_stack_create")

    def destroy(self) -> None:
        if self._handle is not None:
            self._lib.bc_stack_destroy(self._handle)
            self._handle = None

    close = destroy

    def __enter__(self) -> "ComponentStack":
        self._ensure_alive()
        return self

    def __exit__(self, *exc_info: object) -> None:
        self.destroy()

    def __del__(self) -> None:
        try:
            self.destroy()
        except Exception:
            pass

    def _ensure_alive(self) -> None:
        if self._handle is None:
            raise RuntimeError("ComponentStack already destroyed")

    def push(self, component_id: int) -> None:
        self._ensure_alive()
        _check(self._lib.bc_stack_push(self._handle, int(component_id)), "bc_stack_push")

    def pop(self) -> int:
        self._ensure_alive()
        out = ctypes.c_int64(0)
        _check(self._lib.bc_stack_pop(self._handle, ctypes.byref(out)), "bc_stack_pop")
        return int(out.value)

    def peek(self) -> int:
        self._ensure_alive()
        out = ctypes.c_int64(0)
        _check(self._lib.bc_stack_peek(self._handle, ctypes.byref(out)), "bc_stack_peek")
        return int(out.value)

    def size(self) -> int:
        self._ensure_alive()
        out = ctypes.c_size_t(0)
        _check(self._lib.bc_stack_size(self._handle, ctypes.byref(out)), "bc_stack_size")
        return int(out.value)

    def is_empty(self) -> bool:
        self._ensure_alive()
        out = ctypes.c_int(0)
        _check(self._lib.bc_stack_is_empty(self._handle, ctypes.byref(out)), "bc_stack_is_empty")
        return bool(out.value)

    def snapshot(self, limit: int | None = None) -> list[int]:
        """Component IDs top-first (optionally capped at `limit`)."""
        self._ensure_alive()
        total = ctypes.c_size_t(0)
        _check(self._lib.bc_stack_snapshot(self._handle, None, 0, ctypes.byref(total)),
               "bc_stack_snapshot")
        count = int(total.value)
        take = count if limit is None else max(0, min(limit, count))
        if take == 0:
            return []
        buffer = (ctypes.c_int64 * take)()
        total2 = ctypes.c_size_t(0)
        _check(self._lib.bc_stack_snapshot(self._handle, buffer, take, ctypes.byref(total2)),
               "bc_stack_snapshot")
        return [int(buffer[i]) for i in range(take)]

    def clear(self) -> None:
        self._ensure_alive()
        _check(self._lib.bc_stack_clear(self._handle), "bc_stack_clear")

    def __len__(self) -> int:
        return self.size()
