"""Phase 3 ctypes bridge tests: exercise the real compiled C library.

These tests load c-engine/build/buildcheck_dsa.dll (Windows) or
libbuildcheck_dsa.so (Linux) built by c-engine/build.ps1 / Makefile.
If the library file is missing they FAIL loudly (build it first) — a
missing engine must never look like a pass. On machines where Windows
Smart App Control blocks unsigned DLLs, loading fails with WinError 4551;
that failure is an environment limitation, reported as-is.
"""

import ctypes
import math

import pytest

from app.dsa_bridge import (
    BC_COMPONENT_NAME_MAX,
    BC_ERR_DUPLICATE_ID,
    BC_ERR_INVALID_ARGUMENT,
    BC_ERR_NOT_FOUND,
    BC_ERR_STACK_UNDERFLOW,
    Component,
    ComponentList,
    ComponentStack,
    DsaDuplicateIdError,
    DsaInvalidArgumentError,
    DsaNotFoundError,
    DsaStackUnderflowError,
    default_library_path,
    load_library,
)
from app.dsa_bridge.client import _CComponent


@pytest.fixture(scope="module", autouse=True)
def _library_must_exist():
    path = default_library_path()
    assert path.is_file(), (
        f"C library missing at {path}. Build it first: "
        "powershell -ExecutionPolicy Bypass -File .\\c-engine\\build.ps1 (Windows) "
        "or make -C c-engine (Linux)."
    )


def test_library_loads_with_full_signature_contract():
    lib = load_library()
    for name in [
        "bc_list_create", "bc_list_destroy", "bc_list_insert", "bc_list_search",
        "bc_list_update", "bc_list_delete", "bc_list_count", "bc_list_snapshot",
        "bc_stack_create", "bc_stack_destroy", "bc_stack_push", "bc_stack_pop",
        "bc_stack_peek", "bc_stack_size", "bc_stack_is_empty",
        "bc_stack_snapshot", "bc_stack_clear",
    ]:
        func = getattr(lib, name)
        assert func.argtypes is not None, f"{name} missing pinned argtypes"
    # x86-64 layout of bc_component_t must match between C and ctypes
    # (264 = fields + padding to the struct's 8-byte alignment).
    assert ctypes.sizeof(_CComponent) == 264


def test_empty_list():
    with ComponentList() as lst:
        assert lst.count() == 0
        assert len(lst) == 0
        assert lst.snapshot() == []
        with pytest.raises(DsaNotFoundError) as exc:
            lst.search(42)
        assert exc.value.status == BC_ERR_NOT_FOUND
        with pytest.raises(DsaNotFoundError):
            lst.delete(42)
        assert 42 not in lst


def test_insert_and_search_roundtrip():
    with ComponentList() as lst:
        lst.insert(Component(id=1, type="IfcSpace", name="Room 101",
                             source="ifc-file", area=12.5, height=2.7))
        # Dimensions optional: absent must stay absent (None), never invented.
        lst.insert(Component(id=2, type="IfcWall", name="Wall A", source="manual"))

        found = lst.search(1)
        assert found == Component(id=1, type="IfcSpace", name="Room 101",
                                  source="ifc-file", area=12.5, height=2.7)
        nodim = lst.search(2)
        assert nodim.area is None and nodim.height is None
        assert lst.count() == 2
        assert 1 in lst and 3 not in lst


def test_insert_validation_errors():
    with ComponentList() as lst:
        lst.insert(Component(id=1, type="IfcSpace", name="R1", source="s", area=1.0))

        with pytest.raises(DsaDuplicateIdError) as exc:
            lst.insert(Component(id=1, type="IfcWall", name="dup", source="s"))
        assert exc.value.status == BC_ERR_DUPLICATE_ID

        with pytest.raises(DsaInvalidArgumentError) as exc:
            lst.insert(Component(id=2, type="IfcSpace", name="x", source="s", area=-1.0))
        assert exc.value.status == BC_ERR_INVALID_ARGUMENT

        with pytest.raises(DsaInvalidArgumentError):
            lst.insert(Component(id=2, type="IfcSpace", name="x", source="s",
                                 area=math.nan))
        with pytest.raises(DsaInvalidArgumentError):
            lst.insert(Component(id=2, type="IfcSpace", name="x", source="s",
                                 height=math.inf))
        with pytest.raises(DsaInvalidArgumentError):
            lst.insert(Component(id=2, type="IfcSpace",
                                 name="a" * BC_COMPONENT_NAME_MAX, source="s"))

        # Failed inserts changed nothing.
        assert lst.count() == 1


def test_update_semantics():
    with ComponentList() as lst:
        lst.insert(Component(id=7, type="IfcSpace", name="Old", source="ifc",
                             area=10.0, height=3.0))

        updated = lst.update(7, name="New", area=20.0)
        assert updated.name == "New" and updated.area == 20.0
        assert updated.type == "IfcSpace" and updated.source == "ifc"
        assert updated.height == 3.0  # kept

        cleared = lst.update(7, clear_height=True)
        assert cleared.height is None
        assert lst.search(7).height is None

        with pytest.raises(DsaNotFoundError):
            lst.update(999, name="nope")

        with pytest.raises(DsaInvalidArgumentError):
            lst.update(7, area=-5.0)
        assert lst.search(7).area == 20.0  # unchanged after rejected update

        with pytest.raises(ValueError):
            lst.update(7, area=1.0, clear_area=True)


def test_delete_traverse_and_snapshot_order():
    with ComponentList() as lst:
        for i in (1, 2, 3):
            lst.insert(Component(id=i, type="T", name=f"n{i}", source="s", area=float(i)))

        assert [c.id for c in lst.snapshot()] == [1, 2, 3]
        assert [c.id for c in lst] == [1, 2, 3]
        assert [c.id for c in lst.snapshot(limit=2)] == [1, 2]

        lst.delete(2)  # middle
        assert [c.id for c in lst.snapshot()] == [1, 3]
        lst.delete(1)  # head
        lst.delete(3)  # tail / only node
        assert lst.count() == 0

        # Reinsertion after deleting the tail must work.
        lst.insert(Component(id=4, type="T", name="four", source="s"))
        assert lst.search(4).name == "four"


def test_stack_lifo_and_underflow():
    with ComponentStack() as stack:
        assert stack.is_empty() and stack.size() == 0 and len(stack) == 0
        with pytest.raises(DsaStackUnderflowError) as exc:
            stack.pop()
        assert exc.value.status == BC_ERR_STACK_UNDERFLOW
        with pytest.raises(DsaStackUnderflowError):
            stack.peek()

        stack.push(10)
        stack.push(20)
        stack.push(30)
        assert stack.size() == 3 and not stack.is_empty()
        assert stack.peek() == 30
        assert stack.size() == 3  # peek does not remove
        assert stack.snapshot() == [30, 20, 10]  # top-first display
        assert stack.snapshot(limit=2) == [30, 20]

        assert stack.pop() == 30
        assert stack.pop() == 20
        assert stack.pop() == 10
        with pytest.raises(DsaStackUnderflowError):
            stack.pop()

        stack.push(1)
        stack.push(2)
        stack.clear()
        assert stack.is_empty()
        stack.push(99)
        assert stack.pop() == 99


def test_lifecycle_destroy_idempotent_and_use_after_destroy():
    lst = ComponentList()
    lst.insert(Component(id=1, type="T", name="x", source="s"))
    lst.destroy()
    lst.destroy()  # idempotent on the Python side; C called exactly once
    with pytest.raises(RuntimeError):
        lst.count()

    stack = ComponentStack()
    stack.destroy()
    stack.destroy()
    with pytest.raises(RuntimeError):
        stack.push(1)


def test_repeated_create_destroy():
    for i in range(50):
        with ComponentList() as lst:
            lst.insert(Component(id=i, type="T", name="n", source="s", area=1.0))
        with ComponentStack() as stack:
            stack.push(i)
            assert stack.pop() == i
