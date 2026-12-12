# BUILD-CHECK DSA engine — reproducible Windows build (MSYS2 UCRT64 GCC).
#
# Usage (from the project root, in PowerShell):
#   powershell -ExecutionPolicy Bypass -File .\c-engine\build.ps1
#   powershell -ExecutionPolicy Bypass -File .\c-engine\build.ps1 -SkipTests
#   powershell -ExecutionPolicy Bypass -File .\c-engine\build.ps1 -Gcc C:\msys64\ucrt64\bin\gcc.exe
#
# The same C sources build a Linux shared library; see c-engine/README.md.
# All gcc arguments below are relative paths: the script runs from the
# c-engine directory, which also avoids PowerShell 5.1 native-argument
# quoting quirks with absolute -I/-L paths.

param(
    [string]$Gcc = "C:\msys64\ucrt64\bin\gcc.exe",
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $Gcc)) {
    throw "GCC not found at '$Gcc'. Install MSYS2 UCRT64 or pass -Gcc <path-to-gcc.exe>."
}

# MSYS2 GCC needs its own bin directory on PATH (for cc1/as/ld and runtime
# DLLs); without it compilation fails silently. Prepend GCC's directory.
$gccDir = Split-Path -Parent $Gcc
if (($env:PATH -split ';') -notcontains $gccDir) {
    $env:PATH = "$gccDir;$env:PATH"
}

$engineRoot = $PSScriptRoot
$buildDir = Join-Path $engineRoot "build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$common = @("-O2", "-Wall", "-Wextra", "-Werror", "-std=c11", "-Iinclude")

Push-Location $engineRoot
try {
    Write-Host "==> Building Windows DLL with $Gcc"
    & $Gcc @common -DBC_BUILDING_DLL -shared src\component_list.c src\component_stack.c `
        "-Wl,--out-implib,build/libbuildcheck_dsa.dll.a" -o build\buildcheck_dsa.dll
    if ($LASTEXITCODE -ne 0) { throw "DLL build failed (exit $LASTEXITCODE)." }
    Write-Host "    Created $buildDir\buildcheck_dsa.dll (+ import library)"

    if (-not $SkipTests) {
        Write-Host "==> Building C unit tests"
        & $Gcc @common -DBC_USING_DLL tests\test_dsa.c -Lbuild -lbuildcheck_dsa `
            -o build\test_dsa.exe
        if ($LASTEXITCODE -ne 0) { throw "Test build failed (exit $LASTEXITCODE)." }

        Write-Host "==> Running C unit tests"
        # Run from the build directory so Windows finds buildcheck_dsa.dll next to the exe.
        # Start-Process avoids PowerShell raising a terminating error when the
        # OS refuses to launch the (unsigned) test binary.
        $testOut = Join-Path $buildDir "test_dsa.stdout.txt"
        $testErr = Join-Path $buildDir "test_dsa.stderr.txt"
        $proc = $null
        try {
            $proc = Start-Process -FilePath (Join-Path $buildDir "test_dsa.exe") `
                -WorkingDirectory $buildDir -Wait -NoNewWindow -PassThru `
                -RedirectStandardOutput $testOut -RedirectStandardError $testErr
        } catch {
            if ($_.Exception.Message -match "Application Control") {
                Write-Host "WARNING: Smart App Control blocked test_dsa.exe (4551)."
                Write-Host "         Artifacts were built, but C tests could not execute on this machine."
                Write-Host "         See c-engine/README.md ('Application Control blocks unsigned binaries')."
                exit 2
            }
            throw
        }
        Get-Content $testOut -ErrorAction SilentlyContinue
        Get-Content $testErr -ErrorAction SilentlyContinue
        if ($proc.ExitCode -eq 4551) {
            # Windows error 4551: an Application Control policy (Smart App
            # Control) refused to run/load the unsigned binary. The build
            # itself succeeded; execution is blocked by machine policy.
            Write-Host "WARNING: Smart App Control blocked test_dsa.exe (4551)."
            Write-Host "         Artifacts were built, but C tests could not execute on this machine."
            Write-Host "         See c-engine/README.md ('Application Control blocks unsigned binaries')."
            exit 2
        }
        if ($proc.ExitCode -ne 0) { throw "C tests failed (exit $($proc.ExitCode))." }
    }
} finally {
    Pop-Location
}

Write-Host "Build succeeded."
