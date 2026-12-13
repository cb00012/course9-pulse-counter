param([string]$HostCompiler='gcc')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
Push-Location -LiteralPath $projectRoot
try {
    $resolved=(Get-Command $HostCompiler -ErrorAction Stop).Source
    $env:Path=(Split-Path $resolved -Parent)+';'+$env:Path
    & $resolved -std=c11 -Wall -Wextra -Werror -Isrc tests/test_counter.c src/counter.c -o tests/test_counter.exe
    if($LASTEXITCODE -ne 0){throw 'Host test compilation failed'}
    & '.\tests\test_counter.exe'
    if($LASTEXITCODE -ne 0){throw 'Host tests failed'}
} finally {Pop-Location}
