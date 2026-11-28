# Configures and builds every IRQ_* / RTOS_* project in the workspace (Debug preset).
param([string] $Workspace = "D:\STM32\workspace", [string] $Preset = "Debug")
$bin = "C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.2 rel1\bin"
if (Test-Path $bin) { $env:Path = "$bin;$env:Path" }

$projects = Get-ChildItem $Workspace -Directory | Where-Object Name -match '^(IRQ|RTOS)_'
foreach ($d in $projects) {
  Push-Location $d.FullName
  $log = & { cmake --preset $Preset 2>&1; cmake --build --preset $Preset 2>&1 } | Out-String
  Pop-Location
  $elf = Join-Path $d.FullName "build\$Preset\$($d.Name).elf"
  $ok = Test-Path $elf
  $warn = ([regex]::Matches($log, "warning:")).Count
  $mem = ($log -split "`n" | Where-Object { $_ -match '^\s*(FLASH|RAM|ROM|CCMRAM):' } | ForEach-Object { ($_ -replace '\s+', ' ').Trim() }) -join " | "
  "{0,-26} {1}  warnings={2}  {3}" -f $d.Name, $(if ($ok) { "OK  " } else { "FAIL" }), $warn, $mem
  if (-not $ok) {
    $log -split "`n" | Where-Object { $_ -match 'error' } | Select-Object -First 8 | ForEach-Object { "    " + $_.Trim() }
  }
}
