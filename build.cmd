@echo off
rem One-command build of HuxleyMMOGame.exe: FaceFX from source, engine modules, recomp compile + link.
rem Output: out\Binaries (HuxleyMMOGame.exe, .pdb, runtime DLLs). Options are passed to build_all.py (--out DIR, --hooks).
setlocal
call "%~dp0Tools\vsenv.cmd" || exit /b 1
where python >nul 2>nul || (echo build: Python 3 not found on PATH 1>&2 & exit /b 1)
python -I "%~dp0build_all.py" %*
