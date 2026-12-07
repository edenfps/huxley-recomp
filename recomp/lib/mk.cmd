@echo off
call "%~dp0..\..\Tools\vsenv.cmd" || exit /b 1
for %%f in (HanAuthForClient HanReportForClient HanPollForClient) do (
  cl /nologo /c /Gz %%f_stub.c /Fo%%f_stub.obj >nul
  link /nologo /DLL /NOENTRY /NODEFAULTLIB /MACHINE:X86 /DEF:%%f.def %%f_stub.obj /OUT:%%f_stub.dll /IMPLIB:%%f.lib >nul
)
dumpbin /headers HanAuthForClient.lib | findstr /i /c:"Name type" /c:"Symbol name" /c:"DLL name"
