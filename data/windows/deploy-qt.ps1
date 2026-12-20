$ErrorActionPreference = 'Stop'
$build = (Resolve-Path "$PSScriptRoot/../../build").Path
$payload = New-Item -ItemType Directory -Force -Path "$build/windows-dist"
$gui = Join-Path $payload.FullName 'HeadsetControl-GUI.exe'
Copy-Item -LiteralPath "$build/release/HeadsetControl-GUI.exe" -Destination $gui -Force
windeployqt6 --exclude-plugins qsvgicon,qsvg,qico,qjpeg,qgif,qnetworklistmanager,qtuiotouchplugin `
    --no-opengl-sw --no-system-dxc-compiler --no-compiler-runtime --no-translations --no-system-d3d-compiler $gui
if ($LASTEXITCODE -ne 0) { throw "Qt deployment exited with $LASTEXITCODE." }
