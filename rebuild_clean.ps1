# Clean and rebuild CSC8502_Final using MSBuild
Set-Location "E:\CppStudy\CSC8502_Final"

# Find MSBuild
$msbuild = "E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path $msbuild)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\Current\Bin\MSBuild.exe
    }
}

if (-not (Test-Path $msbuild)) {
    throw "MSBuild.exe not found"
}

Write-Host "Using MSBuild: $msbuild"
Write-Host ""
Write-Host "========================================"
Write-Host "CLEAN + REBUILD CSC8502_Final (Release x64)"
Write-Host "========================================"
Write-Host ""

# Clean first
Write-Host "Step 1: Cleaning..."
& "$msbuild" "E:\CppStudy\CSC8502_Final\CSC8502_Final.sln" `
    /t:Clean `
    /p:Configuration=Release `
    /p:Platform=x64 `
    /v:minimal

# Then rebuild
Write-Host ""
Write-Host "Step 2: Rebuilding..."
& "$msbuild" "E:\CppStudy\CSC8502_Final\CSC8502_Final.sln" `
    /t:Rebuild `
    /p:Configuration=Release `
    /p:Platform=x64 `
    /m `
    /v:minimal

$exitCode = $LASTEXITCODE

Write-Host ""
if ($exitCode -eq 0) {
    Write-Host "========================================"
    Write-Host "REBUILD SUCCESSFUL"
    Write-Host "========================================"
} else {
    Write-Host "========================================"
    Write-Host "REBUILD FAILED - Exit Code: $exitCode"
    Write-Host "========================================"
}

exit $exitCode
