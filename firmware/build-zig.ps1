param([string]$Python, [string]$Cmsis)
$ErrorActionPreference = 'Stop'
foreach ($name in 'common_polling','common_interrupt','individual','averaging') {
    $project = Join-Path $PSScriptRoot $name
    $device = Join-Path $Cmsis 'Device/ST/STM32F1xx'
    $elf = Join-Path $project 'firmware.elf'
    & $Python -m ziglang cc -target thumb-freestanding-eabi -mcpu=cortex_m3 -Os -ffreestanding -fno-builtin -nostdlib -DSTM32F103xB "-I$Cmsis/Include" "-I$device/Include" "-Wl,-e,reset,-T,$PSScriptRoot/flash.ld" "$PSScriptRoot/startup.c" "$device/Source/Templates/system_stm32f1xx.c" "$project/src/main.c" -o $elf
    if ($LASTEXITCODE) { throw "Compilation failed for $name" }
    & $Python "$PSScriptRoot/elf_to_hex.py" $elf "$project/firmware.hex"
    if ($LASTEXITCODE) { throw "HEX conversion failed for $name" }
    Get-Item $elf, "$project/firmware.hex" | Select-Object Name, Length
}

