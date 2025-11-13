@echo off
echo ========================================
echo Building CSC8502_Final (Release x64)
echo ========================================
echo.

"E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe" "E:\CppStudy\CSC8502_Final\CSC8502_Final.sln" /t:Build /p:Configuration=Release /p:Platform=x64 /v:minimal /m

if %ERRORLEVEL% EQU 0 (
    echo.
    echo ========================================
    echo BUILD SUCCESSFUL
    echo ========================================
) else (
    echo.
    echo ========================================
    echo BUILD FAILED - Error Code: %ERRORLEVEL%
    echo ========================================
)
echo.
pause
