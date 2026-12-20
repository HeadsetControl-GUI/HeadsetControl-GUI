param(
    [Parameter(Mandatory)]
    [string]$Path
)

$ErrorActionPreference = 'Stop'
$msi = (Resolve-Path -LiteralPath $Path).Path
$installDir = Join-Path $env:ProgramFiles 'HeadsetControl-GUI'
$shortcut = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'HeadsetControl-GUI.lnk'

& "$PSScriptRoot/../../build/wix/wix.exe" msi validate $msi
if ($LASTEXITCODE -ne 0) { throw "MSI validation exited with $LASTEXITCODE." }

function Invoke-MsiTestStep([string]$Operation, [string]$LogName) {
    $log = Join-Path $env:RUNNER_TEMP "HeadsetControl-GUI-$LogName.log"
    $process = Start-Process -FilePath 'msiexec.exe' -ArgumentList @(
        $Operation, "`"$msi`"", '/qn', '/norestart', '/L*v', "`"$log`""
    ) -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) {
        if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 60 }
        throw "MSI $LogName exited with $($process.ExitCode)."
    }
}

if ((Test-Path -LiteralPath $installDir) -or (Test-Path -LiteralPath $shortcut)) {
    throw 'MSI smoke tests require a clean runner.'
}
Invoke-MsiTestStep '/i' 'install'
try {
    $files = @(
        'HeadsetControl-GUI.exe', 'headsetcontrol.exe', 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Widgets.dll',
        'Qt6Network.dll', 'platforms\qwindows.dll', 'msvcp140.dll', 'vcruntime140.dll',
        'licenses\HeadsetControl-GUI-LICENSE.txt', 'licenses\HeadsetControl-LICENSE.txt'
    )
    foreach ($file in $files) {
        if (-not (Test-Path -LiteralPath (Join-Path $installDir $file) -PathType Leaf)) {
            throw "MSI did not install $file."
        }
    }
    if (-not (Test-Path -LiteralPath $shortcut -PathType Leaf)) { throw 'Missing MSI Start menu shortcut.' }
    & "$installDir/headsetcontrol.exe" --version
    if ($LASTEXITCODE -ne 0) { throw 'The bundled HeadsetControl CLI could not start.' }
} finally {
    Invoke-MsiTestStep '/x' 'uninstall'
}
if ((Test-Path -LiteralPath $installDir) -or (Test-Path -LiteralPath $shortcut)) {
    throw 'MSI uninstall left the application folder or Start menu shortcut behind.'
}
