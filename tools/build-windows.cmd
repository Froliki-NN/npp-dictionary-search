@echo off
setlocal
cd /d "%~dp0\.."
rem Run from an x64 or x86 Native Tools Command Prompt for Visual Studio 2022.
where cl >nul 2>nul || (echo Open a Visual Studio Native Tools Command Prompt first. & exit /b 1)
if not exist build\windows mkdir build\windows
rc /nologo /c65001 /fo build\windows\plugin.res /I src src\plugin.rc
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /MT /O2 /W4 /LD /I vendor src\plugin.cpp src\core.cpp build\windows\plugin.res /link /DEF:src\plugin.def /OUT:build\windows\DictionarySearch.dll user32.lib gdi32.lib comctl32.lib comdlg32.lib
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /MT /O2 /I src src\core.cpp tests\core_tests.cpp /Fe:build\windows\core_tests.exe
if errorlevel 1 exit /b 1
build\windows\core_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /MT /O2 /I src src\core.cpp tests\example_tests.cpp /Fe:build\windows\example_tests.exe
if errorlevel 1 exit /b 1
build\windows\example_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /MT /O2 /I vendor tests\dll_smoke.cpp /Fe:build\windows\dll_smoke.exe /link user32.lib
if errorlevel 1 exit /b 1
build\windows\dll_smoke.exe "%CD%\build\windows\DictionarySearch.dll"
if errorlevel 1 exit /b 1
python tests\resource_tests.py build\windows\DictionarySearch.dll
if errorlevel 1 exit /b 1
