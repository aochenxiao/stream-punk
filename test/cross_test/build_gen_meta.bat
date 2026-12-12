@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /utf-8 /std:c++20 /EHsc /Fe:test\cross_test\gen_meta.exe test\cross_test\gen_meta.cpp /I include /I tools\sp-gen /I 3\x64-windows\include
if %ERRORLEVEL% EQU 0 (
    echo Build OK
    test\cross_test\gen_meta.exe
) else (
    echo Build FAILED
)