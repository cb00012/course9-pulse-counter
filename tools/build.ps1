param([switch]$Flash, [ValidateSet(0,1)][int]$DemoSignal=1)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
Push-Location -LiteralPath $projectRoot
try {
    $compiler=(Get-Command arm-none-eabi-gcc -ErrorAction Stop).Source
    $toolBin=Split-Path $compiler -Parent
    $copyTool=Join-Path $toolBin 'arm-none-eabi-objcopy.exe'
    $sizeTool=Join-Path $toolBin 'arm-none-eabi-size.exe'
    New-Item -ItemType Directory -Force -Path build | Out-Null
    $cpu=@('-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard')
    $flags=$cpu+@('-DSTM32F429xx',"-DDEMO_SIGNAL=$DemoSignal",'-Isrc','-Ivendor/CMSIS/Core/Include','-Ivendor/CMSIS/Device/ST/STM32F4xx/Include','-std=c11','-O0','-g3','-ffunction-sections','-fdata-sections','-Wall','-Wextra','-Werror')
    $units=@{'main'='src/main.c';'counter'='src/counter.c';'hardware'='src/hardware.c';'syscalls'='src/syscalls.c';'system'='vendor/CMSIS/Device/ST/STM32F4xx/Source/system_stm32f4xx.c'}
    foreach($unit in $units.Keys){
        & $compiler @flags -c $units[$unit] -o "build/$unit.o"
        if($LASTEXITCODE -ne 0){throw "Compilation failed: $unit"}
    }
    & $compiler @cpu -DSTM32F429xx -x assembler-with-cpp -c startup/startup_stm32f429xx.s -o build/startup.o
    if($LASTEXITCODE -ne 0){throw 'Startup assembly failed'}
    & $compiler @cpu 'build/main.o' 'build/counter.o' 'build/hardware.o' 'build/syscalls.o' 'build/system.o' 'build/startup.o' '-Tld/STM32F429ZITX_FLASH.ld' '--specs=nano.specs' '--specs=nosys.specs' '-Wl,--gc-sections' '-Wl,-Map=build/course9_counter.map' -o 'build/course9_counter.elf'
    if($LASTEXITCODE -ne 0){throw 'Link failed'}
    & $copyTool -O ihex build/course9_counter.elf build/course9_counter.hex
    if($LASTEXITCODE -ne 0){throw 'HEX export failed'}
    & $copyTool -O binary build/course9_counter.elf build/course9_counter.bin
    if($LASTEXITCODE -ne 0){throw 'BIN export failed'}
    & $sizeTool build/course9_counter.elf
    Write-Output "BUILD PASS; DEMO_SIGNAL=$DemoSignal"
    if($Flash){
        & openocd -f openocd.cfg -c 'program build/course9_counter.elf verify reset exit'
        if($LASTEXITCODE -ne 0){throw 'Programming failed'}
    }
} finally {Pop-Location}
