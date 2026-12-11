# Run inside a Visual Studio Developer PowerShell configured for x64.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
cmake --preset win-release
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
cmake --build --preset win-release
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
# NSIS must be installed on the development PC. It is not needed on the player's PC.
cpack --config out/build/win-release/CPackConfig.cmake -C Release -B dist
if ($LASTEXITCODE -ne 0) { throw 'Installer generation failed; check NSIS installation' }
Write-Host 'Installer output: dist/AbyssDaughter-0.1.0-win64.exe'
