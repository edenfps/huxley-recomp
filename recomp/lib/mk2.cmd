@echo off
call "%~dp0..\..\Tools\vsenv.cmd" || exit /b 1
cl /nologo /c /Gz d3dx9_31_stub.c /Fod3dx9_31_stub.obj >nul
link /nologo /DLL /NOENTRY /NODEFAULTLIB /MACHINE:X86 /DEF:d3dx9_31.def d3dx9_31_stub.obj /OUT:d3dx9_31_stub.dll /IMPLIB:d3dx9_31.lib >nul
