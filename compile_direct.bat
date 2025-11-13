@echo off
setlocal
set MSBUILD="E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"
set PROJECT="E:\CppStudy\CSC8502_Final\CSC8502_Final\CSC8502_Final.vcxproj"

echo ========================================
echo Compiling CSC8502_Final
echo ========================================
echo Project: %PROJECT%
echo.

%MSBUILD% %PROJECT% /p:Configuration=Release /p:Platform=x64 /v:minimal /m

echo.
if %ERRORLEVEL% EQU 0 (
    echo BUILD SUCCESS
) else (
    echo BUILD FAILED: %ERRORLEVEL%
)
echo ========================================
