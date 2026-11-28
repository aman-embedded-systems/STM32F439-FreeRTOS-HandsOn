<#
  Creates a standalone CMake project (for VS Code + STM32Cube extension) for the
  STM32F439NI from an STM324x9I_EVAL example in the STM32CubeF4 package.

  - The example's own sources (Inc/, Src/) are COPIED into the project so you can edit them.
  - HAL, CMSIS, BSP and FreeRTOS are REFERENCED from the STM32CubeF4 package (CUBE_F4 path).
  - Target define is switched from STM32F429xx to STM32F439xx; F439 startup file is used.

  Usage:
    .\New-F439Project.ps1 -Example Examples\GPIO\GPIO_EXTI
    .\New-F439Project.ps1 -Example Applications\FreeRTOS\FreeRTOS_Queues -Name RTOS_Queues
#>
param(
  [Parameter(Mandatory)] [string] $Example,
  [string] $Name,
  [string] $CubeF4 = "D:\STM32\STM32CubeF4",
  [string] $Workspace = "D:\STM32\workspace",
  [switch] $Force
)
$ErrorActionPreference = "Stop"

$board   = Join-Path $CubeF4 "Projects\STM324x9I_EVAL"
$exRoot  = (Resolve-Path (Join-Path $board $Example)).Path
$ide     = Join-Path $exRoot "STM32CubeIDE"
if (-not $Name) { $Name = Split-Path $exRoot -Leaf }
$dest    = Join-Path $Workspace $Name
if (Test-Path $dest) {
  if (-not $Force) { throw "Project folder already exists: $dest (use -Force to overwrite generated files; your Src/Inc edits are kept)" }
}
New-Item -ItemType Directory -Force $dest, "$dest\cmake", "$dest\Startup", "$dest\.vscode" | Out-Null

$cubeFwd = ($CubeF4 -replace '\\','/').TrimEnd('/')
function To-CMakePath([string]$abs) {
  $abs = [IO.Path]::GetFullPath($abs)
  if ($abs.StartsWith($exRoot, [StringComparison]::OrdinalIgnoreCase)) {
    return '${CMAKE_CURRENT_SOURCE_DIR}' + ($abs.Substring($exRoot.Length) -replace '\\','/')
  }
  if ($abs.StartsWith($CubeF4, [StringComparison]::OrdinalIgnoreCase)) {
    return '${CUBE_F4}' + ($abs.Substring($CubeF4.TrimEnd('\').Length) -replace '\\','/')
  }
  return ($abs -replace '\\','/')
}

# --- copy the example's own code (keep user edits on re-run) ---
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

# --- sources from the CubeIDE .project linked resources ---
[xml]$proj = Get-Content "$ide\.project"
$sources = New-Object System.Collections.Generic.List[string]
foreach ($l in $proj.projectDescription.linkedResources.link) {
  $uri = [string]$l.locationURI
  if ($uri -notmatch '\.(c|s|S)$') { continue }
  if ($uri -match '^PARENT-(\d+)-PROJECT_LOC/(.*)$') {
    $base = $ide
    for ($i = 0; $i -lt [int]$Matches[1]; $i++) { $base = Split-Path $base -Parent }
    $abs = Join-Path $base ($Matches[2] -replace '/','\')
  } else { continue }
  $sources.Add((To-CMakePath $abs))
}
# syscalls/sysmem shipped inside the STM32CubeIDE folder
Get-ChildItem $ide -Recurse -File -Include syscalls.c,sysmem.c | ForEach-Object {
  Copy-Item $_.FullName "$dest\Startup\$($_.Name)" -Force
  $sources.Add('${CMAKE_CURRENT_SOURCE_DIR}/Startup/' + $_.Name)
}
# F439 startup + linker script
Copy-Item "$CubeF4\Drivers\CMSIS\Device\ST\STM32F4xx\Source\Templates\gcc\startup_stm32f439xx.s" "$dest\Startup\startup_stm32f439xx.s" -Force
$ld = Get-ChildItem $ide -Filter *.ld | Select-Object -First 1
Copy-Item $ld.FullName "$dest\STM32F439NIHX_FLASH.ld" -Force
$sources.Add('${CMAKE_CURRENT_SOURCE_DIR}/Startup/startup_stm32f439xx.s')

# --- include paths and defines from the .cproject (Debug config, C compiler) ---
[xml]$cp = Get-Content "$ide\.cproject"
$cfg = $cp.SelectNodes("//configuration") | Where-Object { $_.name -eq 'Debug' } | Select-Object -First 1
if (-not $cfg) { $cfg = $cp.SelectNodes("//configuration") | Select-Object -First 1 }
$cTool = $cfg.SelectNodes(".//tool") | Where-Object { $_.superClass -like '*c.compiler' } | Select-Object -First 1
$incs = @(); $defs = @()
foreach ($o in $cTool.option) {
  if ($o.superClass -like '*includepaths*') { $incs += $o.listOptionValue | ForEach-Object { $_.value } }
  if ($o.superClass -like '*definedsymbols*') { $defs += $o.listOptionValue | ForEach-Object { $_.value } }
}
$buildDir = Join-Path $ide "Debug"
$incs = $incs | ForEach-Object { To-CMakePath (Join-Path $buildDir ($_ -replace '/','\')) } | Select-Object -Unique
$defs = $defs | Where-Object { $_ -ne 'DEBUG' } | ForEach-Object { if ($_ -eq 'STM32F429xx') { 'STM32F439xx' } else { $_ } } | Select-Object -Unique

$srcBlock = ($sources | Select-Object -Unique | ForEach-Object { "    `"$_`"" }) -join "`n"
$incBlock = ($incs | ForEach-Object { "    `"$_`"" }) -join "`n"
$defBlock = ($defs | ForEach-Object { "    $_" }) -join "`n"

@"
# Generated from STM324x9I_EVAL/$($Example -replace '\\','/') for STM32F439NI
cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project($Name C ASM)

# Path to the STM32CubeF4 firmware package (HAL, CMSIS, BSP, FreeRTOS)
set(CUBE_F4 "$cubeFwd" CACHE PATH "STM32CubeF4 package root")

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

target_link_options(`${PROJECT_NAME} PRIVATE
    -T`${CMAKE_CURRENT_SOURCE_DIR}/STM32F439NIHX_FLASH.ld
    -Wl,-Map=`${PROJECT_NAME}.map
)

# Print size and produce .hex/.bin after build
add_custom_command(TARGET `${PROJECT_NAME} POST_BUILD
    COMMAND `${CMAKE_SIZE} `$<TARGET_FILE:`${PROJECT_NAME}>
    COMMAND `${CMAKE_OBJCOPY} -O ihex   `$<TARGET_FILE:`${PROJECT_NAME}> `${PROJECT_NAME}.hex
    COMMAND `${CMAKE_OBJCOPY} -O binary `$<TARGET_FILE:`${PROJECT_NAME}> `${PROJECT_NAME}.bin
)
"@ | Set-Content -Encoding utf8 "$dest\CMakeLists.txt"

# --- toolchain file (same layout STM32CubeMX generates) ---
@'
set(CMAKE_SYSTEM_NAME               Generic)
set(CMAKE_SYSTEM_PROCESSOR          arm)

set(CMAKE_C_COMPILER_ID GNU)
set(CMAKE_CXX_COMPILER_ID GNU)

set(TOOLCHAIN_PREFIX                arm-none-eabi-)
set(CMAKE_C_COMPILER                ${TOOLCHAIN_PREFIX}gcc)
set(CMAKE_ASM_COMPILER              ${CMAKE_C_COMPILER})
set(CMAKE_CXX_COMPILER              ${TOOLCHAIN_PREFIX}g++)
set(CMAKE_LINKER                    ${TOOLCHAIN_PREFIX}g++)
set(CMAKE_OBJCOPY                   ${TOOLCHAIN_PREFIX}objcopy)
set(CMAKE_SIZE                      ${TOOLCHAIN_PREFIX}size)

set(CMAKE_EXECUTABLE_SUFFIX_ASM     ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C       ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX     ".elf")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Cortex-M4F (STM32F439)
set(TARGET_FLAGS "-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard")

# *_INIT variables are applied once, so flags are not duplicated when CMake
# re-reads this file for its internal compiler checks.
set(CMAKE_C_FLAGS_INIT   "${TARGET_FLAGS} -Wall -fdata-sections -ffunction-sections")
set(CMAKE_ASM_FLAGS_INIT "${TARGET_FLAGS} -x assembler-with-cpp -MMD -MP")

set(CMAKE_C_FLAGS_DEBUG_INIT   "-O0 -g3")
set(CMAKE_C_FLAGS_RELEASE_INIT "-Os -g0")

set(CMAKE_EXE_LINKER_FLAGS_INIT "${TARGET_FLAGS} --specs=nano.specs -Wl,--gc-sections -Wl,--start-group -lc -lm -Wl,--end-group -Wl,--print-memory-usage")
'@ | Set-Content -Encoding utf8 "$dest\cmake\gcc-arm-none-eabi.cmake"

@'
{
    "version": 3,
    "configurePresets": [
        {
            "name": "default",
            "hidden": true,
            "generator": "Ninja",
            "binaryDir": "${sourceDir}/build/${presetName}",
            "toolchainFile": "${sourceDir}/cmake/gcc-arm-none-eabi.cmake",
            "cacheVariables": { "CMAKE_EXPORT_COMPILE_COMMANDS": "ON" }
        },
        { "name": "Debug",   "inherits": "default", "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" } },
        { "name": "Release", "inherits": "default", "cacheVariables": { "CMAKE_BUILD_TYPE": "Release" } }
    ],
    "buildPresets": [
        { "name": "Debug",   "configurePreset": "Debug" },
        { "name": "Release", "configurePreset": "Release" }
    ]
}
'@ | Set-Content -Encoding utf8 "$dest\CMakePresets.json"

# --- debug configs: ST-LINK via STM32Cube extension, plus Cortex-Debug fallback ---
@"
{
    "version": "0.2.0",
    "configurations": [
        {
            "type": "stlinkgdbtarget",
            "request": "launch",
            "name": "STM32Cube: ST-LINK debug ($Name)",
            "origin": "snippet",
            "cwd": "`${workspaceFolder}",
            "preBuild": "`${command:st-stm32-ide-debug-launch.build}",
            "runEntry": "main",
            "imagesAndSymbols": [
                { "imageFileName": "`${workspaceFolder}/build/Debug/$Name.elf" }
            ]
        },
        {
            "type": "cortex-debug",
            "request": "launch",
            "name": "Cortex-Debug: ST-LINK ($Name)",
            "servertype": "stlink",
            "cwd": "`${workspaceFolder}",
            "executable": "`${workspaceFolder}/build/Debug/$Name.elf",
            "device": "STM32F439NI",
            "runToEntryPoint": "main",
            "rtos": "$(if ($sources -match 'FreeRTOS') { 'FreeRTOS' } else { '' })"
        }
    ]
}
"@ | Set-Content -Encoding utf8 "$dest\.vscode\launch.json"

@'
{
    "cmake.useCMakePresets": "always",
    "cmake.configureOnOpen": true,
    "C_Cpp.default.compileCommands": "${workspaceFolder}/build/Debug/compile_commands.json"
}
'@ | Set-Content -Encoding utf8 "$dest\.vscode\settings.json"

"build/" | Set-Content -Encoding utf8 "$dest\.gitignore"
Write-Host "Created $dest  ($($sources.Count) sources, $($incs.Count) include dirs, defines: $($defs -join ', '))"
