param(
    [string]$OutDir = "$PSScriptRoot\build",
    [string]$QtRoot = $env:MSYSTEM_PREFIX,
    [switch]$Deploy
)
$ErrorActionPreference = 'Stop'
$prefix = @()
if ($QtRoot) {
    $env:PATH = "$QtRoot\bin;$env:PATH"
    $prefix += "-DCMAKE_PREFIX_PATH=$QtRoot"
}
& cmake -S $PSScriptRoot -B $OutDir -G Ninja -DCMAKE_BUILD_TYPE=Release @prefix -DLABELER_QA=OFF
if ($LASTEXITCODE) {throw "Drive Labeler configuration failed."}
& cmake --build $OutDir
if ($LASTEXITCODE) {throw "Drive Labeler build failed."}
& ctest --test-dir $OutDir --output-on-failure
if ($LASTEXITCODE) {throw "Model tests failed."}
if ($Deploy) {
    & windeployqt6 --release --no-translations "$OutDir\drive-labeler.exe"
    if ($LASTEXITCODE) {throw "Qt deployment failed."}
}
