# Force clean all intermediate files and rebuild
Set-Location "E:\CppStudy\CSC8502_Final"

Write-Host "========================================"
Write-Host "FORCE CLEAN + REBUILD"
Write-Host "========================================"
Write-Host ""

# Delete all intermediate and output directories
Write-Host "Deleting x64 output directories..."
if (Test-Path "x64") {
    Remove-Item -Path "x64" -Recurse -Force
    Write-Host "  Deleted: x64\"
}

if (Test-Path "CSC8502_Final\x64") {
    Remove-Item -Path "CSC8502_Final\x64" -Recurse -Force
    Write-Host "  Deleted: CSC8502_Final\x64\"
}

if (Test-Path "external\CSC8502 GLTF\nclgl\x64") {
    Remove-Item -Path "external\CSC8502 GLTF\nclgl\x64" -Recurse -Force
    Write-Host "  Deleted: external\CSC8502 GLTF\nclgl\x64\"
}

Write-Host ""

# Find MSBuild
$msbuild = "E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path $msbuild)) {
    throw "MSBuild.exe not found at: $msbuild"
}

Write-Host "Using MSBuild: $msbuild"
Write-Host ""
Write-Host "Building fresh..."
Write-Host ""

# Rebuild everything from scratch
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
    Write-Host "BUILD SUCCESSFUL"
    Write-Host "========================================"
    Write-Host ""
    Write-Host "Executable location:"
    if (Test-Path "x64\Release\CSC8502_Final.exe") {
        Write-Host "  x64\Release\CSC8502_Final.exe"
    }
} else {
    Write-Host "========================================"
    Write-Host "BUILD FAILED - Exit Code: $exitCode"
    Write-Host "========================================"
}

exit $exitCode
