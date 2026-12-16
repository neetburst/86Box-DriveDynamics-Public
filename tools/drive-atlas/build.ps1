param([string]$OutDir="$PSScriptRoot\build", [string]$Toolchain=$env:MSYSTEM_PREFIX)
$ErrorActionPreference='Stop'
if ($Toolchain) { $env:PATH="$Toolchain\bin;$env:PATH" }
$physical="$PSScriptRoot\physical"
if(!(Test-Path $physical)){$physical="$PSScriptRoot\..\..\src\storage\physical"}
New-Item $OutDir -ItemType Directory -Force | Out-Null
$out=(Resolve-Path $OutDir).Path
& cmake -S $physical -B "$out\engine" -G Ninja -DCMAKE_BUILD_TYPE=Release
if($LASTEXITCODE){throw 'Engine configuration failed'}
& cmake --build "$out\engine" -j 6
if($LASTEXITCODE){throw 'Engine build failed'}
Copy-Item "$out\engine\drivedynamics.dll" $out
& gcc -std=c11 -O2 -Wall -Wextra -static-libgcc "-I$physical" "$PSScriptRoot\atlas.c" "-L$out\engine" -ldrivedynamics -lws2_32 -lbcrypt -lshell32 -mwindows -o "$out\DriveAtlas.exe"
if($LASTEXITCODE){throw 'Native bridge build failed'}
& node "$PSScriptRoot\build.cjs" "$out\index.html"
if($LASTEXITCODE){throw 'Scene packaging failed'}
Copy-Item "$PSScriptRoot\assets\*" $out -Recurse -Force
Copy-Item "$PSScriptRoot\README.md" $out
Copy-Item "$PSScriptRoot\vendor\LICENSE" "$out\Three-LICENSE.txt"
