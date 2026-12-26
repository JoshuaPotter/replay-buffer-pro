; Inno Setup script for the Windows installer. Built by .github/scripts/Package-Windows.ps1, which
; passes the values below from buildspec.json, and tested by .github/scripts/Test-WindowsInstaller.ps1.
;
;   Name, DisplayName, Version, Publisher, Website   plugin metadata
;   MinObsMajor, MinObsMinor                         oldest OBS that loads this build
;   SourceDir                                        folder holding bin\ and data\
;   OutputDir, OutputName                            where the .exe goes, and its name without .exe

[Setup]
; Never change AppId: it is how an update finds the installed version.
AppId={#Name}
AppName={#DisplayName}
AppVersion={#Version}
AppVerName={#DisplayName} {#Version}
AppPublisher={#Publisher}
AppPublisherURL={#Website}
AppSupportURL={#Website}
VersionInfoVersion={#Version}
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
SetupIconFile=installer.ico
UninstallDisplayIcon={uninstallexe}
WizardStyle=modern dynamic
WizardSmallImageFile=installer.png
Compression=lzma2
SolidCompression=yes

; The one folder OBS reads third-party plugins from. Portable OBS uses the .zip instead.
DefaultDirName={commonappdata}\obs-studio\plugins\{#Name}
UsePreviousAppDir=no
DisableDirPage=yes
DirExistsWarning=no
DisableProgramGroupPage=yes
; Standard users can add files under ProgramData, so an elevated uninstaller must not run from there.
UninstallFilesDir={commonpf64}\{#DisplayName}

PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

; OBS holds this mutex while it runs. Setup asks the user to close OBS and never closes it itself,
; because it may be recording.
AppMutex=OBSStudioCore
CloseApplications=no
; Settings are deleted from the profile of the user who uninstalls.
UsedUserAreasWarning=no

[Messages]
SetupAppRunningError=OBS Studio is open.%n%nFinish any recording or stream and close OBS, then click OK to continue, or Cancel to exit.
UninstallAppRunningError=OBS Studio is open.%n%nFinish any recording or stream and close OBS, then click OK to continue, or Cancel to exit.
FinishedHeadingLabel=[name] is installed
FinishedLabel=In OBS Studio, open Docks > [name] to show the dock.%n%nIf it is your first time, tick Enable Replay Buffer in Settings > Output.
FinishedLabelNoIcons=In OBS Studio, open Docks > [name] to show the dock.%n%nIf it is your first time, tick Enable Replay Buffer in Settings > Output.

[InstallDelete]
; Files an older version left behind, including one copied in by hand from the .zip
Type: filesandordirs; Name: "{app}\bin"
Type: filesandordirs; Name: "{app}\data"
; 1.4.0 and older lived inside the OBS folder. OBS would load both copies.
Type: files; Name: "{code:ObsDir}\obs-plugins\64bit\{#Name}.dll"
Type: files; Name: "{code:ObsDir}\obs-plugins\64bit\{#Name}.pdb"
Type: filesandordirs; Name: "{code:ObsDir}\data\obs-plugins\{#Name}"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion recursesubdirs

[Run]
; OBS looks for its data relative to the working folder
Filename: "{code:ObsDir}\bin\64bit\obs64.exe"; WorkingDir: "{code:ObsDir}\bin\64bit"; Description: "Open OBS Studio"; Flags: postinstall nowait skipifsilent skipifdoesntexist runasoriginaluser unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{app}"

[Code]
{ The OBS folder from its own installer, then from Steam, then the default one. }
function ObsDir(Param: String): String;
begin
  if not (RegQueryStringValue(HKLM32, 'SOFTWARE\OBS Studio', '', Result) or
          RegQueryStringValue(HKLM64, 'SOFTWARE\OBS Studio', '', Result) or
          RegQueryStringValue(HKLM64, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 1905180', 'InstallLocation', Result)) or
     (Result = '') then
    Result := ExpandConstant('{commonpf64}\obs-studio');
  Result := RemoveBackslashUnlessRoot(Result);
end;

function InitializeSetup(): Boolean;
var
  ObsExe, Found, Problem: String;
  Version: Int64;
begin
  Result := True;
  ObsExe := ObsDir('') + '\bin\64bit\obs64.exe';

  if not GetPackedVersion(ObsExe, Version) then
    Problem := 'Setup could not find OBS Studio on this PC.'
  else if ComparePackedVersion(Version, PackVersionComponents({#MinObsMajor}, {#MinObsMinor}, 0, 0)) < 0 then
  begin
    GetVersionNumbersString(ObsExe, Found);
    Problem := 'This PC has OBS Studio ' + Found + '.';
  end;

  if Problem <> '' then
  begin
    Log('OBS check: ' + Problem);
    Result := SuppressibleMsgBox(Problem + #13#10#13#10 +
      '{#DisplayName} needs OBS Studio {#MinObsMajor}.{#MinObsMinor} or later, and older versions do not load it.' + #13#10#13#10 +
      'Install it anyway?', mbConfirmation, MB_YESNO, IDYES) = IDYES;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Settings: String;
begin
  Settings := ExpandConstant('{userappdata}\obs-studio\plugin_config\{#Name}');
  if (CurUninstallStep = usPostUninstall) and DirExists(Settings) and not UninstallSilent and
     (MsgBox('Delete your save buttons, hotkeys and other {#DisplayName} settings too?' + #13#10#13#10 +
             'Choose No to keep them for a later install.', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES) then
    DelTree(Settings, True, True, True);
end;
