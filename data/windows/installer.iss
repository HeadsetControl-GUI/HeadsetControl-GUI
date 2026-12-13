#define AppName "HeadsetControl-GUI"
#define AppExeName AppName + ".exe"
#define ProjectUrl "https://github.com/HeadsetControl-GUI/HeadsetControl-GUI"

#ifndef AppVersion
  #define AppVersion "dev"
#endif
#ifndef PayloadDir
  #define PayloadDir "..\..\build\windows-dist"
#endif
#ifndef DependenciesDir
  #define DependenciesDir "..\..\build\windows-installer"
#endif

[Setup]
AppId={{22F0F777-680D-48DD-A3DC-D83F7F9B08BD}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=HeadsetControl-GUI Contributors
AppPublisherURL={#ProjectUrl}
AppSupportURL={#ProjectUrl}/issues
AppUpdatesURL={#ProjectUrl}/releases/latest
VersionInfoProductTextVersion={#AppVersion}
DefaultDirName={localappdata}\Programs\{#AppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppExeName}
PrivilegesRequired=lowest
SetupArchitecture=x64
MinVersion=10.0.17763
SetupIconFile=..\..\src\Resources\headphones-exe.ico
OutputDir=..\..\build
OutputBaseFilename=HeadsetControl-GUI_windows_x64_setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "{#PayloadDir}\{#AppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PayloadDir}\*"; DestDir: "{app}"; Excludes: "{#AppExeName},headsetcontrol.exe"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#DependenciesDir}\runtime\*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#DependenciesDir}\headsetcontrol.exe"; DestDir: "{app}"; Flags: onlyifdoesntexist
Source: "{#DependenciesDir}\HeadsetControl-LICENSE.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}\licenses"; DestName: "HeadsetControl-GUI-LICENSE.txt"; Flags: ignoreversion

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExeName}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
