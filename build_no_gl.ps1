# Build without Whole Program Optimization (GL) to avoid C1047
Set-Location "E:\CppStudy\CSC8502_Final"

$msbuild = "E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"

Write-Host "========================================"
Write-Host "BUILD (Disable WholeProgramOptimization)"
Write-Host "========================================"
Write-Host ""

& "$msbuild" "E:\CppStudy\CSC8502_Final\CSC8502_Final.sln" `
    /t:Build `
    /p:Configuration=Release `
    /p:Platform=x64 `
    /p:WholeProgramOptimization=false `
    /p:LinkTimeCodeGeneration= `
    /m `
    /v:minimal

$exitCode = $LASTEXITCODE

Write-Host ""
if ($exitCode -eq 0) {
    Write-Host "========================================"
    Write-Host "BUILD SUCCESSFUL"
    Write-Host "========================================"
} else {
    Write-Host "========================================"
    Write-Host "BUILD FAILED - Exit Code: $exitCode"
    Write-Host "========================================"
}

exit $exitCode
