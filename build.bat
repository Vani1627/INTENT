@echo off
setlocal
where g++ >nul 2>nul
if errorlevel 1 (
    echo ERROR: g++ was not found. Install MinGW-w64/MSYS2 and add its bin directory to PATH.
    exit /b 1
)
if not exist build mkdir build
g++ -std=c++17 -O2 -Wall -Wextra -pedantic -Icompiler\include compiler\main.cpp compiler\lexer\lexer.cpp compiler\parser\parser.cpp compiler\runtime\runtime.cpp -o build\intent.exe
if errorlevel 1 (
    echo ERROR: INTENT compilation failed.
    exit /b 1
)
echo Built build\intent.exe
