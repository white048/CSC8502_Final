# Build projects sequentially to avoid toolset mismatch
Set-Location "E:\CppStudy\CSC8502_Final"

$msbuild = "E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"

Write-Host "========================================"
Write-Host "SEQUENTIAL BUILD"
Write-Host "========================================"
Write-Host ""

# Build nclgl project alone first
Write-Host "Step 1: Building nclgl library..."
& "$msbuild" "external\CSC8502 GLTF\nclgl\nclgl.vcxproj" `
    /p:Configuration=Release `
    /p:Platform=x64 `
    /p:PlatformToolset=v143 `
    /v:minimal

if ($LASTEXITCODE -ne 0) {
    Write-Host "nclgl build failed!"
    exit 1
}

Write-Host ""
Write-Host "Step 2: Building main project..."
& "$msbuild" "CSC8502_Final\CSC8502_Final.vcxproj" `
    /p:Configuration=Release `
    /p:Platform=x64 `
    /p:PlatformToolset=v143 `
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
