# BUILD-CHECK DSA engine (C library + Python ctypes bridge)

A memory-safe C library providing:

- **Singly linked list** of normalized building components
  (`id`, `type`, `name`, optional `area`, optional `height`, `source`, `next`).
- **Stack of component IDs** implemented with linked-list nodes (O(1) push/pop at the head).

C owns all heap memory. Python (`backend/app/dsa_bridge`) holds only opaque
handles and mirrors every signature in `include/buildcheck_dsa.h` exactly.
Read that header first — it documents ownership/lifetime rules, validation
rules, update semantics, snapshot semantics, and every error code.

## Windows build (MSYS2 UCRT64 GCC)

Prerequisite: MSYS2 with the UCRT64 toolchain (`C:\msys64\ucrt64\bin\gcc.exe`).

```powershell
# From the project root. -ExecutionPolicy Bypass is process-scoped (avoids a
# persistent execution-policy change). The script prepends GCC's directory
# to PATH itself — MSYS2 GCC compilation fails silently without it.
powershell -ExecutionPolicy Bypass -File .\c-engine\build.ps1
# Options: -SkipTests | -Gcc <path-to-gcc.exe>
```

Equivalent manual commands (from the `c-engine/` directory, with
`C:\msys64\ucrt64\bin` on `PATH`):

```bat
gcc -O2 -Wall -Wextra -Werror -std=c11 -Iinclude -DBC_BUILDING_DLL -shared ^
  src\component_list.c src\component_stack.c ^
  -Wl,--out-implib,build/libbuildcheck_dsa.dll.a -o build\buildcheck_dsa.dll
gcc -O2 -Wall -Wextra -Werror -std=c11 -Iinclude -DBC_USING_DLL ^
  tests\test_dsa.c -Lbuild -lbuildcheck_dsa -o build\test_dsa.exe
build\test_dsa.exe   :: run from build\ so the DLL beside it is found
```

Artifacts (in `c-engine/build/`, git-ignored): `buildcheck_dsa.dll`,
`libbuildcheck_dsa.dll.a` (import library for linking C code),
`test_dsa.exe`.

## Linux build

The Windows `.dll` does **not** work on Linux (different binary format and
C runtime). Build a shared library instead:

```sh
make -C c-engine            # produces c-engine/build/libbuildcheck_dsa.so
make -C c-engine test       # builds + runs the C unit tests
make -C c-engine clean
```

or manually:

```sh
cc -O2 -Wall -Wextra -Werror -std=c11 -Iinclude -fPIC -shared \
  src/component_list.c src/component_stack.c \
  -o build/libbuildcheck_dsa.so -lm
```

Requirements: any C11 compiler (`gcc`/`clang`), `make` (optional),
glibc. The Python bridge picks `buildcheck_dsa.dll` on Windows and
`libbuildcheck_dsa.so` elsewhere, or `$BUILDCHECK_DSA_LIB` if set.

## Tests

```powershell
# C unit tests (Windows): built and run by build.ps1 above.
# C unit tests (Linux):   make -C c-engine test

# Python ctypes bridge tests (project venv interpreter, from project root):
.venv\Scripts\python.exe -m pytest backend\tests\test_dsa_bridge.py -v
```

C tests cover: empty list/stack, insert/search (including absent
dimensions), duplicate IDs, invalid arguments (NULL/overlong strings,
negative/NaN/infinite dimensions), update (including clearing a dimension
and no-change-on-invalid), delete head/middle/tail, traversal/snapshot
order and capacity limits, stack LIFO/peek/snapshot/clear, underflow, and
repeated create/destroy. Allocation-failure (`calloc` → NULL) paths are
code-reviewed but not fault-injected; NULL-handle validation is tested.

## Application Control blocks unsigned binaries (Windows)

On 2026-12-12 this machine's **Smart App Control** (mode:
VerifiedAndReputable, enforced — Code Integrity events 3077/3118) refused
to execute the unsigned `test_dsa.exe` and to load the unsigned
`buildcheck_dsa.dll` from Python, both with Windows error **4551**, even
after `Unblock-File` and from other directories. Compilation and linking
succeeded cleanly (`-Wall -Wextra -Werror`); only *execution/loading* was
blocked. MSYS2's own shipped binaries run because their hashes have
Microsoft reputation; newly built unique binaries do not.

Until that is resolved for a given binary, run the tests on a machine
without Smart App Control enforced (e.g. a VM), or sign the DLL/EXE with
a trusted code-signing certificate. Do not weaken system security policy
without the machine owner's explicit decision. This is an environment
limitation, not a code defect: `build.ps1` exits with code 2 and a clear
warning in this situation instead of claiming the tests passed.
