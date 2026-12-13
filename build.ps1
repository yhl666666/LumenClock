param([string]$Zig)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if (!$Zig) {
    if (Get-Command zig -ErrorAction SilentlyContinue) {
        $Zig = 'zig'
    } else {
        $Zig = "$env:TEMP\lglass-zig-014\ziglang\zig.exe"
        if (!(Test-Path -LiteralPath $Zig)) {
            throw 'Zig 0.14.1 required. See README.md.'
        }
    }
}
if (!(Test-Path -LiteralPath src\clock.ico)) { & .\tools\icon.ps1 }
New-Item -ItemType Directory -Force -Path build | Out-Null
& $Zig rc /I src /fo build/clock.res src/clock.rc
if ($LASTEXITCODE) { throw 'Resource compiler failed' }
& $Zig cc src/main.c build/clock.res -o LumenClock.exe -Os -s -Wall -Wextra -municode '-Wl,/subsystem:windows' -luser32 -lgdi32 -lshell32 -lole32 -lwindowscodecs -luuid -ladvapi32 -limm32
if ($LASTEXITCODE) { throw 'Compiler failed. Close LumenClock before rebuilding.' }
Get-Item -LiteralPath LumenClock.exe | Select-Object FullName, Length
