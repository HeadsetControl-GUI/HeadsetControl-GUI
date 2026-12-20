param(
    [ValidatePattern('^[0-9A-Za-z][0-9A-Za-z._+-]*$')]
    [string]$Version = 'dev',
    [string]$OutputDirectory = "$PSScriptRoot/../../build",
    [ValidateSet('Exe', 'Msi', 'Both')]
    [string]$Format = 'Exe'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$stage = Join-Path $root 'build/windows-installer'
$runtime = New-Item -ItemType Directory -Force (Join-Path $stage 'runtime')

if (-not $env:VCToolsRedistDir) {
    throw 'Run this script from an x64 Visual Studio developer shell.'
}
$crt = @(Get-ChildItem -LiteralPath (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT')
if ($crt.Count -ne 1 -or -not (Test-Path (Join-Path $crt[0].FullName 'msvcp140.dll'))) {
    throw "Could not locate the x64 Visual C++ redistributable DLLs in $env:VCToolsRedistDir."
}
Get-ChildItem -LiteralPath $crt[0].FullName -File -Filter '*.dll' | Copy-Item -Destination $runtime.FullName -Force

function Get-VerifiedDownload($Url, $Path, $Sha256) {
    Invoke-WebRequest -Uri $Url -OutFile $Path
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Sha256) {
        throw "SHA-256 mismatch for $Url"
    }
}

$headsetControlRelease = 'https://github.com/Sapd/HeadsetControl/releases/download/4.3.0'
Get-VerifiedDownload "$headsetControlRelease/headsetcontrol-windows-x86_64.exe" "$stage/headsetcontrol.exe" `
    'e371da043710ddb8fc70af77f2ccad1cd03f8c6f49ba423e08764ad7a94a3c40'
Get-VerifiedDownload "$headsetControlRelease/headsetcontrol-4.3.0.tar.gz" "$stage/headsetcontrol-source.tar.gz" `
    '918dcacf8aef347744b36b2d259d76880fa64b3869f0f8ef26b6576b873d28a7'
tar.exe -xf "$stage/headsetcontrol-source.tar.gz" -C "$stage" headsetcontrol-4.3.0/license
if ($LASTEXITCODE -ne 0) { throw 'Could not extract the HeadsetControl license.' }
Copy-Item -LiteralPath "$stage/headsetcontrol-4.3.0/license" -Destination "$stage/HeadsetControl-LICENSE.txt" -Force

if ($Format -ne 'Exe') {
    dotnet tool install wix --version 5.0.2 --tool-path "$root/build/wix" --allow-roll-forward
    if ($LASTEXITCODE -ne 0) { throw "WiX installation exited with $LASTEXITCODE." }
    & "$PSScriptRoot/build-msi.ps1" -Version $Version -OutputDirectory $OutputDirectory
    if ($Format -eq 'Msi') { return }
}

$innoBootstrap = Join-Path $stage 'innosetup-7.1.1-x64.exe'
Get-VerifiedDownload 'https://github.com/jrsoftware/issrc/releases/download/is-7_1_1/innosetup-7.1.1-x64.exe' $innoBootstrap `
    '8a5a6711c3766a6e5fb74f280ba0e3551e719ce94538d901fdbd1f8f9920b3f0'
$innoDir = Join-Path $stage 'inno'
$bootstrap = Start-Process -FilePath $innoBootstrap -ArgumentList @(
    '/PORTABLE=1', '/CURRENTUSER', '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/DIR=`"$innoDir`""
) -WindowStyle Hidden -Wait -PassThru
if ($bootstrap.ExitCode -ne 0) { throw "Inno Setup bootstrap exited with $($bootstrap.ExitCode)." }

$output = New-Item -ItemType Directory -Force $OutputDirectory
& "$innoDir/ISCC.exe" "/DAppVersion=$Version" "/O$($output.FullName)" "$PSScriptRoot/installer.iss"
if ($LASTEXITCODE -ne 0) { throw "Installer compilation exited with $LASTEXITCODE." }
