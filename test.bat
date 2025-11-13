@echo off
cd /d "E:\CppStudy\CSC8502_Final\x64\Release"
echo ========================================
echo Testing Blue Cube Application
echo ========================================
echo.
CSC8502_Final.exe 2>&1
echo.
echo ========================================
echo Exit Code: %ERRORLEVEL%
echo ========================================
echo.
pause
