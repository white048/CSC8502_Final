@echo off
cd /d "E:\CppStudy\CSC8502_Final\x64\Release"
echo Running CSC8502_Final.exe...
CSC8502_Final.exe > output.txt 2>&1
echo Exit code: %ERRORLEVEL%
pause
