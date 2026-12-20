param(
    [ValidatePattern('^[0-9A-Za-z][0-9A-Za-z._+-]*$')]
    [string]$Version = 'dev',
    [string]$OutputDirectory = "$PSScriptRoot/../../build"
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path "$PSScriptRoot/../../build").Path
$payload = Join-Path $build 'windows-dist'
$dependencies = Join-Path $build 'windows-installer'
$wix = Join-Path $build 'wix/wix.exe'

# Windows Installer compares three numeric fields. RCs and their final release
# share a version, so the package also permits same-version upgrades.
if ($Version -match '^v?(\d+)\.(\d+)\.(\d+)(?:[-+].*)?$') {
    $productVersion = [version]::new($Matches[1], $Matches[2], $Matches[3])
} else {
    $productVersion = [version]::new(0, 0, [int]$env:GITHUB_RUN_NUMBER)
}
if ($productVersion.Major -gt 255 -or $productVersion.Minor -gt 255 -or $productVersion.Build -gt 65535) {
    throw "MSI product version $productVersion exceeds the Windows Installer limits of 255.255.65535."
}

# Reuse the Qt deployment and verified dependencies staged by build-installer.ps1.
foreach ($file in "$payload/platforms/qwindows.dll", "$dependencies/runtime/msvcp140.dll") {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Missing $file. Deploy Qt and run build-installer.ps1 first."
    }
}
$output = New-Item -ItemType Directory -Force -Path $OutputDirectory
$msi = Join-Path $output.FullName 'HeadsetControl-GUI_windows_x64.msi'
& $wix build "$PSScriptRoot/installer.wxs" -arch x64 -pdbtype none -out $msi `
    -d "ProductVersion=$productVersion" -d "PayloadDir=$payload" -d "DependenciesDir=$dependencies"
if ($LASTEXITCODE -ne 0) { throw "WiX build exited with $LASTEXITCODE." }
