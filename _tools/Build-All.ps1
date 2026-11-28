# Configures and builds every firmware image in this repo (one CMake tree).
param([ValidateSet("Debug","Release")] [string] $Preset = "Debug")
$root = Split-Path $PSScriptRoot -Parent
$bin = "C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.2 rel1\bin"
if (Test-Path $bin) { $env:Path = "$bin;$env:Path" }
Push-Location $root
try {
  cmake --preset $Preset
  if ($LASTEXITCODE) { throw "configure failed" }
  cmake --build --preset $Preset
  if ($LASTEXITCODE) { throw "build failed" }
  Get-ChildItem "build\$Preset" -Recurse -Filter *.elf | Sort-Object FullName | ForEach-Object {
    "{0,-30} {1,8:N0} bytes" -f $_.BaseName, $_.Length
  }
} finally { Pop-Location }
