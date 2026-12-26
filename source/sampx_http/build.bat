@echo off
setlocal

:: Try both common VS 2022 install paths
set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
if not exist %VCVARS% set VCVARS="C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
if not exist %VCVARS% set VCVARS="C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat"
if not exist %VCVARS% (
    echo [presmod_http] ERROR: Could not find vcvars32.bat — install Visual Studio 2022 Build Tools.
    exit /b 1
)

call %VCVARS% >nul || exit /b 1
cd /d "%~dp0"
if not exist obj mkdir obj

cl /nologo /O2 /MT /EHsc /std:c++17 /W4 /WX- ^
   /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS ^
   /Foobj\ sampx_http.cpp ^
   /LD /link /DEF:sampx_http.def /OUT:presmod_http.dll /IMPLIB:obj\presmod_http.lib ^
   ws2_32.lib || exit /b 1

echo [presmod_http] OK: presmod_http.dll
