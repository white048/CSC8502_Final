# Build CSC8502_Final using MSBuild
Set-Location "E:\CppStudy\CSC8502_Final"

# Try to find MSBuild via vswhere
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = $null

if (Test-Path $vswhere) {
    Write-Host "Finding MSBuild via vswhere..."
    $msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\Current\Bin\MSBuild.exe
    if ($msbuild) {
        Write-Host "MSBuild found: $msbuild"
    }
}

# Fallback to common path
if (-not $msbuild) {
    Write-Host "vswhere not found or failed, using fallback path..."
    $msbuild = "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
    if (-not (Test-Path $msbuild)) {
        $msbuild = "E:\001_VisualStudio\Community\MSBuild\Current\Bin\MSBuild.exe"
    }
}

if (-not (Test-Path $msbuild)) {
    throw "MSBuild.exe not found at: $msbuild"
}

Write-Host "Using MSBuild: $msbuild"
Write-Host ""
Write-Host "========================================"
Write-Host "Building CSC8502_Final (Release x64)"
Write-Host "========================================"
Write-Host ""

# Build the solution
& "$msbuild" "E:\CppStudy\CSC8502_Final\CSC8502_Final.sln" `
    /t:Build `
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
} else {
    Write-Host "========================================"
    Write-Host "BUILD FAILED - Exit Code: $exitCode"
    Write-Host "========================================"
}

exit $exitCode
