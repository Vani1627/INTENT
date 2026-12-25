@echo off
setlocal
if not exist build\intent.exe call build.bat
if errorlevel 1 exit /b 1
python tests\run_tests.py build\intent.exe
exit /b %errorlevel%
