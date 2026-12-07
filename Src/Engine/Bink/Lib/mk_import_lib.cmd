@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul
dumpbin /exports C:\Games\Huxley_RecompTest\Binaries\binkw32.dll | findstr /i "_Bink" > C:\HuxleyEngine3240\Src\Engine\Bink\Lib\exports.txt
cd /d C:\HuxleyEngine3240\Src\Engine\Bink\Lib
lib /nologo /machine:x86 /def:binkw32.def /out:C:\HuxleyEngine3240\ThirdParty\Lib\binkw32.lib
