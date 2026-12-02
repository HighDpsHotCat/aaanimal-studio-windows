#ifndef AppVersion
  #error AppVersion is required
#endif
#ifndef Repository
  #error Repository is required
#endif
[Setup]
AppId={{9C1B6518-8F03-4484-9F8C-B8413B34EB08}
AppName=AAAnimal Studio
AppVersion={#AppVersion}
AppPublisher=AAAnimal Studio
AppPublisherURL=https://github.com/{#Repository}
AppSupportURL=https://github.com/{#Repository}/issues
DefaultDirName={localappdata}\Programs\AAAnimal Studio
DefaultGroupName=AAAnimal Studio
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
UninstallDisplayIcon={app}\AAAnimalStudio.exe
OutputDir={#ReleaseDir}
OutputBaseFilename=AAAnimalStudio-Setup-{#AppVersion}-x64
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=yes
ArchiveExtraction=full
DisableProgramGroupPage=yes
CloseApplications=yes
RestartApplications=no
InfoBeforeFile=install-notes.txt
SetupLogging=yes

[Languages]
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "바탕 화면 바로 가기 만들기"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
#include PayloadInclude

[Icons]
Name: "{userprograms}\AAAnimal Studio"; Filename: "{app}\AAAnimalStudio.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\AAAnimal Studio"; Filename: "{app}\AAAnimalStudio.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\AAAnimalStudio.exe"; Description: "AAAnimal Studio 실행"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent
