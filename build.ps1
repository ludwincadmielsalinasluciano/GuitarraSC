# Prepara dependencias, compila y ejecuta las pruebas.
#   .\build.ps1                    compila en build\
#   .\build.ps1 -Instalar          copia además el VST3 a la carpeta de plugins del usuario
param([string]$Carpeta = "build", [switch]$SinPruebas, [switch]$Instalar)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
function Invoke-Tool([string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe terminó con el código $LASTEXITCODE" }
}
foreach ($tool in "git", "cmake", "ninja", "clang++") {
    if (!(Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Falta $tool. Mira los requisitos en README.md" }
}
if (!(Test-Path "third_party/JUCE/modules/juce_core") -or !(Test-Path "third_party/NeuralAmpModelerCore/Dependencies/eigen/Eigen")) {
    Invoke-Tool git @("submodule", "update", "--init", "--recursive", "--depth", "1")
}
if (!(git -C third_party/JUCE rev-parse HEAD).StartsWith("29396c2")) { throw "Se requiere JUCE 8.0.12 (29396c2)" }
$patch = "../../patches/llvm-mingw.patch"
git -C third_party/JUCE apply --reverse --check --quiet $patch
if ($LASTEXITCODE -ne 0) { Invoke-Tool git @("-C", "third_party/JUCE", "apply", $patch) }

$jobs = [Math]::Max(1, [Environment]::ProcessorCount - 2)
Invoke-Tool cmake @("-S", ".", "-B", $Carpeta, "-G", "Ninja", "-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++", "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG")
Invoke-Tool cmake @("--build", $Carpeta, "--parallel", "$jobs")
if (!$SinPruebas) { Invoke-Tool ctest @("--test-dir", $Carpeta, "--parallel", "4", "--output-on-failure") }
if ($Instalar) {
    $target = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
    New-Item -ItemType Directory -Force $target | Out-Null
    Copy-Item -Recurse -Force (Join-Path $Carpeta "GuitarraSC.vst3") $target
    Write-Host "VST3 instalado en $target"
}
Write-Host "Listo: $Carpeta\GuitarraSC.exe"
