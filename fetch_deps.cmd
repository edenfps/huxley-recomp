@echo off
rem Copies the commercial SDK files the build needs (listed in Tools\commercial_deps.txt) into this repository
rem from a UE3 Development tree, verifying each one first.
rem Usage: fetch_deps.cmd PATH-TO-Development\External [--src PATH-TO-Development\Src]
setlocal
where python >nul 2>nul || (echo fetch_deps: Python 3 not found on PATH 1>&2 & exit /b 1)
python -I "%~dp0Tools\commercial_deps.py" fetch %*
