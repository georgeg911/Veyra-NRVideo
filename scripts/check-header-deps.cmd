@echo off
rem Pre-deploy self check for the header dependency tracking.
rem
rem The logic lives in check-header-deps.py; this wrapper only prepares the
rem environment (vcvars64 puts ninja and cl on PATH) and forwards the exit code.
rem
rem Usage:
rem   check-header-deps.cmd                 uses ..\..\build
rem   check-header-deps.cmd <build-dir>     explicit build directory
rem
rem Exit code 0 = safe to deploy, non-zero = stop and fix.
rem
rem Comments are English on purpose: cmd mis-parses non-ASCII bytes in .cmd files.

setlocal
set VSLANG=1033
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set "PY="
where py >nul 2>&1 && set "PY=py"
if not defined PY (
  where python >nul 2>&1 && set "PY=python"
)
if not defined PY (
  echo [FAIL] No Python found. Install Python 3, or run check-header-deps.py yourself.
  exit /b 1
)

"%PY%" "%~dp0check-header-deps.py" %*
exit /b %ERRORLEVEL%
