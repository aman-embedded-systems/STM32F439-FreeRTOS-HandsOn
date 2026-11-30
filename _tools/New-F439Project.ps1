<#
  Imports an STM324x9I_EVAL example from the STM32CubeF4 package into this workspace,
  retargeted to the STM32F439NI.

  - The example's own sources (Inc/, Src/) are COPIED so you can edit them.
  - HAL, CMSIS, BSP and FreeRTOS come from this repo's Drivers/ and Middlewares/
    folders (CMake variable CUBE_F4 = repo root), so Ctrl+click goes into them.
  - STM32F429xx is replaced by STM32F439xx and the F439 startup file is used.

  After running, add the folder to the list in the top-level CMakeLists.txt.

  Usage:
    .\_tools\New-F439Project.ps1 -Example Examples\GPIO\GPIO_EXTI -Category 02_Interrupts -Name IRQ_01_GPIO_EXTI
#>
param(
  [Parameter(Mandatory)] [string] $Example,
  [Parameter(Mandatory)] [string] $Category,
  [string] $Name,
  [string] $CubeF4 = "D:\STM32\STM32CubeF4",
  [string] $Workspace = (Split-Path $PSScriptRoot -Parent),
  [switch] $Force
)
$ErrorActionPreference = "Stop"

$exRoot = (Resolve-Path (Join-Path $CubeF4 "Projects\STM324x9I_EVAL\$Example")).Path
$ide    = Join-Path $exRoot "STM32CubeIDE"
if (-not $Name) { $Name = Split-Path $exRoot -Leaf }
$dest   = Join-Path $Workspace "$Category\$Name"
if ((Test-Path $dest) -and -not $Force) { throw "Already exists: $dest (use -Force to regenerate build files; your Src/Inc edits are kept)" }
New-Item -ItemType Directory -Force $dest, "$dest\Startup" | Out-Null

function To-CMakePath([string]$abs) {
  $abs = [IO.Path]::GetFullPath($abs)
  if ($abs.StartsWith($exRoot, [StringComparison]::OrdinalIgnoreCase)) {
    return '${CMAKE_CURRENT_SOURCE_DIR}' + ($abs.Substring($exRoot.Length) -replace '\\','/')
  }
  if ($abs.StartsWith($CubeF4, [StringComparison]::OrdinalIgnoreCase)) {
    $rel = $abs.Substring($CubeF4.TrimEnd('\').Length)
    # only keep package paths that exist in this repo
    if (-not (Test-Path (Join-Path $Workspace $rel))) { return $null }
    return '${CUBE_F4}' + ($rel -replace '\\','/')
  }
  return ($abs -replace '\\','/')
}

foreach ($d in "Inc","Src") {
  if (Test-Path "$exRoot\$d") {
    New-Item -ItemType Directory -Force "$dest\$d" | Out-Null
    Get-ChildItem "$exRoot\$d" -File | ForEach-Object {
      $t = Join-Path "$dest\$d" $_.Name
      if (-not (Test-Path $t)) { Copy-Item $_.FullName $t }
    }
  }
}
Copy-Item "$exRoot\readme.txt" "$dest\readme.txt" -Force

[xml]$proj = Get-Content "$ide\.project"
$sources = New-Object System.Collections.Generic.List[string]
foreach ($l in $proj.projectDescription.linkedResources.link) {
  $uri = [string]$l.locationURI
  if ($uri -notmatch '\.(c|s|S)$') { continue }
  if ($uri -match '^PARENT-(\d+)-PROJECT_LOC/(.*)$') {
    $base = $ide
    for ($i = 0; $i -lt [int]$Matches[1]; $i++) { $base = Split-Path $base -Parent }
    $p = To-CMakePath (Join-Path $base ($Matches[2] -replace '/','\'))
    if ($p) { $sources.Add($p) } else { Write-Warning "Not in repo, skipped: $uri" }
  }
}
Get-ChildItem $ide -Recurse -File -Include syscalls.c,sysmem.c | ForEach-Object {
  Copy-Item $_.FullName "$dest\Startup\$($_.Name)" -Force
  $sources.Add('${CMAKE_CURRENT_SOURCE_DIR}/Startup/' + $_.Name)
}
# Use the generic F439 startup, unless ST's own startup does something special:
# the *_DataMemory examples start on a temporary stack in internal SRAM (__initial_spTop)
# because their real stack lives in external SRAM/SDRAM that is not running yet at reset.
$stStartup = Get-ChildItem $ide -Recurse -Filter *.s | Select-Object -First 1
if ($stStartup -and (Select-String -Path $stStartup.FullName -Pattern '__initial_spTop' -Quiet)) {
  Copy-Item $stStartup.FullName "$dest\Startup\startup_stm32f439xx.s" -Force
  Write-Host "  using ST's own startup file ($($stStartup.Name)): temporary stack in internal SRAM"
} else {
  Copy-Item "$Workspace\Drivers\CMSIS\Device\ST\STM32F4xx\Source\Templates\gcc\startup_stm32f439xx.s" "$dest\Startup\startup_stm32f439xx.s" -Force
}
$ld = Get-ChildItem $ide -Filter *.ld | Select-Object -First 1
Copy-Item $ld.FullName "$dest\STM32F439NIHX_FLASH.ld" -Force
$sources.Add('${CMAKE_CURRENT_SOURCE_DIR}/Startup/startup_stm32f439xx.s')

[xml]$cp = Get-Content "$ide\.cproject"
$cfg = $cp.SelectNodes("//configuration") | Where-Object { $_.name -eq 'Debug' } | Select-Object -First 1
if (-not $cfg) { $cfg = $cp.SelectNodes("//configuration") | Select-Object -First 1 }
$cTool = $cfg.SelectNodes(".//tool") | Where-Object { $_.superClass -like '*c.compiler' } | Select-Object -First 1
$incs = @(); $defs = @()
foreach ($o in $cTool.option) {
  if ($o.superClass -like '*includepaths*')   { $incs += $o.listOptionValue | ForEach-Object { $_.value } }
  if ($o.superClass -like '*definedsymbols*') { $defs += $o.listOptionValue | ForEach-Object { $_.value } }
}
$buildDir = Join-Path $ide "Debug"
$incs = $incs | ForEach-Object { To-CMakePath (Join-Path $buildDir ($_ -replace '/','\')) } | Where-Object { $_ } | Select-Object -Unique
$defs = $defs | Where-Object { $_ -ne 'DEBUG' } | ForEach-Object { if ($_ -eq 'STM32F429xx') { 'STM32F439xx' } else { $_ } } | Select-Object -Unique

$srcBlock = ($sources | Select-Object -Unique | ForEach-Object { "    `"$_`"" }) -join "`n"
$incBlock = ($incs | ForEach-Object { "    `"$_`"" }) -join "`n"
$defBlock = ($defs | ForEach-Object { "    $_" }) -join "`n"

@"
# $Name - from STM324x9I_EVAL/$($Example -replace '\\','/') (STM32CubeF4), retargeted to STM32F439NI
# Built from the top-level CMakeLists.txt; HAL/CMSIS/BSP/FreeRTOS come from `${CUBE_F4} (repo root).
project($Name C ASM)

add_executable(`${PROJECT_NAME}
$srcBlock
)

target_include_directories(`${PROJECT_NAME} PRIVATE
$incBlock
)

target_compile_definitions(`${PROJECT_NAME} PRIVATE
$defBlock
    `$<`$<CONFIG:Debug>:DEBUG>
)

f439_finish_target(`${PROJECT_NAME} `${CMAKE_CURRENT_SOURCE_DIR}/STM32F439NIHX_FLASH.ld)
"@ | Set-Content -Encoding utf8 "$dest\CMakeLists.txt"

Write-Host "Created $Category\$Name ($($sources.Count) sources). Add 'add_subdirectory($Category/$Name)' to CMakeLists.txt"
