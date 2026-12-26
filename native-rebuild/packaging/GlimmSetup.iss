#ifndef SourceDir
#error SourceDir must point to the staging directory created by stage-preview.ps1
#endif
#ifndef OutputDir
#error OutputDir must be supplied
#endif
#ifndef OutputBaseFilename
#define OutputBaseFilename "Glimm-Setup-x64"
#endif
#ifndef AppVersion
#error AppVersion must be read from the staged Glimm.exe
#endif
#ifndef BuildCommit
#error BuildCommit must identify the staged source
#endif

[Setup]
AppId={{025D6EBA-7CC2-481F-B63C-B83A709D09E5}
AppName=Glimm
AppVersion={#AppVersion}
AppVerName=Glimm {#AppVersion} ({#BuildCommit})
AppPublisher=Glimm
AppPublisherURL=https://github.com/Starfie1d1272/Glimm
AppSupportURL=https://github.com/Starfie1d1272/Glimm/issues
AppUpdatesURL=https://github.com/Starfie1d1272/Glimm/releases
DefaultDirName={localappdata}\Programs\Glimm
UsePreviousAppDir=yes
DefaultGroupName=Glimm
DisableProgramGroupPage=yes
DisableDirPage=auto
DirExistsWarning=auto
UninstallLogMode=append
UninstallDisplayIcon={app}\Glimm.exe
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
AppMutex=Local\GlazeNook.Shell.v1
SetupMutex=Local\Glimm.Setup.v1
CloseApplications=no
RestartApplications=no
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBaseFilename}
SetupIconFile=glimm.ico
Compression=lzma2/fast
SolidCompression=yes
WizardStyle=modern
VersionInfoVersion={#AppVersion}
VersionInfoCompany=Glimm
VersionInfoDescription=Glimm Setup
VersionInfoProductName=Glimm

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "chinesesimp"; MessagesFile: "installer-languages\ChineseSimplified.isl"

[CustomMessages]
english.LaunchGlimm=Open Glimm
chinesesimp.LaunchGlimm=打开 Glimm
english.DesktopShortcut=Create a desktop shortcut
chinesesimp.DesktopShortcut=创建桌面快捷方式
english.CloseGlimm=Exit Glimm from the system tray, then continue.
chinesesimp.CloseGlimm=请从系统托盘退出 Glimm，再继续安装。
english.WrongFolder=Choose a dedicated Glimm folder. An upgrade must use the existing installation directory.
chinesesimp.WrongFolder=请选择 Glimm 专用文件夹，升级时请使用原安装目录。
english.UninstallRecovery=Open Glimm and exit from its tray after restoring the Windows taskbar; then try uninstalling again. Your data has been kept.
chinesesimp.UninstallRecovery=请打开 Glimm 并恢复 Windows 任务栏，然后从系统托盘退出，再重试卸载。你的数据已保留。
english.UninstallStartup=Could not clear Glimm startup registration. Open Glimm, turn off startup in Settings, exit, and try again.
chinesesimp.UninstallStartup=无法清理 Glimm 的开机启动项。请打开 Glimm，在设置中关闭开机启动，退出后重试。
english.WebView2Missing=Install Microsoft Edge WebView2 Runtime before opening Glimm: https://developer.microsoft.com/microsoft-edge/webview2/#download
chinesesimp.WebView2Missing=请先安装 Microsoft Edge WebView2 Runtime，再启动 Glimm：https://developer.microsoft.com/microsoft-edge/webview2/#download

[Files]
; Only verified staged payload. Never include user files, so Inno's normal
; uninstall log removes program files and leaves local preferences/wallpapers.
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Registry]
; A fresh install uses a per-user data root independent of the program.
; Keep the registered path even on uninstall so reinstall opens the same data.
Root: HKCU; Subkey: "Software\GlazeNook"; ValueType: string; ValueName: "DataDirectory"; ValueData: "{code:DefaultDataDirectory}"; Flags: createvalueifdoesntexist; Check: ShouldSetDefaultDataDirectory
Root: HKCU; Subkey: "Software\GlazeNook"; ValueType: string; ValueName: "InstalledDirectory"; ValueData: "{app}"; Flags: uninsdeletevalue

Root: HKCU; Subkey: "Software\Classes\AppUserModelId\Starfie1d.Glimm"; ValueType: string; ValueName: "DisplayName"; ValueData: "Glimm"; Flags: uninsdeletevalue uninsdeletekeyifempty

[Dirs]
; Existing user data beside older binaries is intentionally untouched.
Name: "{code:DefaultDataDirectory}"; Flags: uninsneveruninstall; Check: ShouldSetDefaultDataDirectory

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopShortcut}"; Flags: unchecked

[Icons]
Name: "{userprograms}\Glimm"; Filename: "{app}\Glimm.exe"; WorkingDir: "{app}"; AppUserModelID: "Starfie1d.Glimm"
Name: "{userdesktop}\Glimm"; Filename: "{app}\Glimm.exe"; WorkingDir: "{app}"; Tasks: desktopicon; AppUserModelID: "Starfie1d.Glimm"

[Run]
Filename: "{app}\Glimm.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchGlimm}"; Flags: postinstall nowait skipifsilent

[Code]
function ShouldSetDefaultDataDirectory: Boolean;
var
  Existing: String;
begin
  Result := not RegQueryStringValue(HKCU, 'Software\GlazeNook', 'DataDirectory', Existing);
end;

function DefaultDataDirectory(Param: String): String;
begin
  // An unregistered older preview may have put its profile beside the program.
  if DirExists(ExpandConstant('{app}\GlazeNookData')) and
     FileExists(ExpandConstant('{app}\GlazeNookData\application-settings.json')) then
    Result := ExpandConstant('{app}\GlazeNookData')
  else
    Result := ExpandConstant('{localappdata}\GlazeNook');
end;

function WebView2Installed(Root: Integer; const Key: String): Boolean;
var
  Version: String;
begin
  Result := RegQueryStringValue(Root, Key, 'pv', Version) and
    (Version <> '') and (Version <> '0.0.0.0');
end;

function IsOwnedRunCommand: Boolean;
var
  Command, OldExecutable: String;
  Quote: Integer;
begin
  Result := False;
  if not RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'GlazeNook', Command) then Exit;
  if Copy(Command, 1, 1) <> '"' then Exit;
  Quote := Pos('"', Copy(Command, 2, Length(Command)));
  if Quote = 0 then Exit;
  OldExecutable := Copy(Command, 2, Quote - 1);
  // Restrict migration to Glimm's previous default install or one registered
  // installation. Portable or unrelated startup commands remain explicit.
  if CompareText(OldExecutable, ExpandConstant('{localappdata}\Programs\Glimm\Glimm.exe')) <> 0 then Exit;
  Result := CompareText(Copy(Command, Quote + 2, Length(Command)), ' --tray-only') = 0;
end;

procedure RemoveRetiredNotificationRecord;
var
  Key: String;
  Values, Subkeys: TArrayOfString;
  I: Integer;
begin
  Key := 'Software\Microsoft\Windows\CurrentVersion\Notifications\Settings\Starfie1d.GlazeNook';
  // Keep any personal notification settings; remove only the old identity
  // delivery bookkeeping, never unrelated records.
  if not RegGetValueNames(HKCU, Key, Values) then Exit;
  if not RegGetSubkeyNames(HKCU, Key, Subkeys) then Exit;
  if GetArrayLength(Subkeys) <> 0 then Exit;
  for I := 0 to GetArrayLength(Values) - 1 do
    if (CompareText(Values[I], 'LastNotificationAddedTime') <> 0) and
       (CompareText(Values[I], 'PeriodicNotificationCount') <> 0) then Exit;
  for I := 0 to GetArrayLength(Values) - 1 do
    RegDeleteValue(HKCU, Key, Values[I]);
  RegDeleteKeyIfEmpty(HKCU, Key);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then Exit;
  RemoveRetiredNotificationRecord;
  if IsOwnedRunCommand then
    RegWriteStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'GlazeNook',
      '"' + ExpandConstant('{app}\Glimm.exe') + '" --tray-only');
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Previous: String;
begin
  Result := '';
  if CheckForMutexes('Local\GlazeNook.Shell.v1') then
  begin
    Result := CustomMessage('CloseGlimm');
    Exit;
  end;
  if RegQueryStringValue(HKCU, 'Software\GlazeNook', 'InstalledDirectory', Previous) and
    (CompareText(RemoveBackslashUnlessRoot(Previous), RemoveBackslashUnlessRoot(ExpandConstant('{app}'))) <> 0) then
  begin
    Result := CustomMessage('WrongFolder');
    Exit;
  end;
  if CompareText(RemoveBackslashUnlessRoot(ExtractFileDrive(ExpandConstant('{app}'))), RemoveBackslashUnlessRoot(ExpandConstant('{app}'))) = 0 then
  begin
    Result := CustomMessage('WrongFolder');
    Exit;
  end;
  if not WebView2Installed(HKLM32, 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}') and
     not WebView2Installed(HKLM64, 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}') and
     not WebView2Installed(HKCU, 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}') then
  begin
    Result := CustomMessage('WebView2Missing');
    Exit;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Code: Integer;
begin
  if CurUninstallStep <> usUninstall then Exit;
  // AppMutex has already required a normal tray exit. The app-side command
  // only reads the existing recovery journal and removes its owned startup.
  // It does not start a desktop, mutate Explorer, or delete profile files.
  Code := 5;
  if Exec(ExpandConstant('{app}\Glimm.exe'), '--prepare-uninstall',
      ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0) then Exit;
  if Code = 4 then
    SuppressibleMsgBox(CustomMessage('UninstallRecovery'), mbError, MB_OK, IDOK)
  else
    SuppressibleMsgBox(CustomMessage('UninstallStartup'), mbError, MB_OK, IDOK);
  Abort;
end;
