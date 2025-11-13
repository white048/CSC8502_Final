@echo off
set MSBUILD="E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"
set PROJECT="E:\CppStudy\CSC8502_Final\CSC8502_Final\CSC8502_Final.vcxproj"

echo ========================================
echo Cleaning and Rebuilding CSC8502_Final
echo ========================================
echo.

%MSBUILD% %PROJECT% /t:Clean /p:Configuration=Release /p:Platform=x64 /v:minimal /nologo
echo Clean complete
echo.

%MSBUILD% %PROJECT% /t:Rebuild /p:Configuration=Release /p:Platform=x64 /v:minimal /m

echo.
if %ERRORLEVEL% EQU 0 (
    echo ========================================
    echo BUILD SUCCESS!
    echo ========================================
) else (
    echo ========================================
    echo BUILD FAILED: Error Code %ERRORLEVEL%
    echo ========================================
)
