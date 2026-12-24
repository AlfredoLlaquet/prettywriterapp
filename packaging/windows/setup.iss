; Pass AppVersion, PayloadDir and OutputFolder from the staged build.
#ifndef AppVersion
  #error AppVersion is required
#endif
#ifndef PayloadDir
  #error PayloadDir is required
#endif
#ifndef OutputFolder
  #error OutputFolder is required
#endif
#ifndef InstallerName
  #define InstallerName "PrettyWriter-" + AppVersion + "-Windows-x64-Setup"
#endif

[Setup]
AppId=org.thecrumbs.PrettyWriter
AppName=Pretty Writer™
AppVersion={#AppVersion}
AppPublisher=Alfredo Llaquet-Alsina
AppPublisherURL=https://github.com/AlfredoLlaquet/prettywriterapp
AppSupportURL=https://github.com/AlfredoLlaquet/prettywriterapp/issues
AppUpdatesURL=https://github.com/AlfredoLlaquet/prettywriterapp/releases
DefaultDirName={localappdata}\Programs\Pretty Writer™
DefaultGroupName=Pretty Writer™
DisableProgramGroupPage=yes
AllowNoIcons=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.18362
AppMutex=Local\org.thecrumbs.PrettyWriter.Running
CloseApplications=no
RestartApplications=no
ChangesAssociations=yes
WizardStyle=modern
DisableWelcomePage=no
UninstallDisplayIcon={app}\prettywriter.exe
SetupIconFile=prettywriter.ico
OutputDir={#OutputFolder}
OutputBaseFilename={#InstallerName}
Compression=lzma2
SolidCompression=yes
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Pretty Writer™ Setup

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked
Name: "openwith"; Description: "List Pretty Writer™ in &Open with for text files"; GroupDescription: "File Explorer:"

[Dirs]
Name: "{localappdata}\prettywriter\tools"; Flags: uninsneveruninstall

[Files]
Source: "{#PayloadDir}\LICENSE"; DestName: "PrettyWriter-License.txt"; Flags: dontcopy
Source: "{#PayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\Pretty Writer™"; Filename: "{app}\prettywriter.exe"
Name: "{userdesktop}\Pretty Writer™"; Filename: "{app}\prettywriter.exe"; Tasks: desktopicon

[InstallDelete]
Type: files; Name: "{userdesktop}\Pretty Writer™.lnk"; Check: not WizardIsTaskSelected('desktopicon') and WasDesktopShortcutSelected

[Registry]
; The default handler and UserChoice belong to Windows and the writer.
Root: HKCU; Subkey: "Software\Classes\PrettyWriter.Text"; ValueType: string; ValueData: "Text manuscript"; Flags: uninsdeletekey; Tasks: openwith
Root: HKCU; Subkey: "Software\Classes\PrettyWriter.Text\DefaultIcon"; ValueType: string; ValueData: """{app}\prettywriter.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "Software\Classes\PrettyWriter.Text\shell\open\command"; ValueType: string; ValueData: """{app}\prettywriter.exe"" -- ""%1"""; Tasks: openwith
Root: HKCU; Subkey: "Software\Classes\.txt\OpenWithProgids"; ValueType: string; ValueName: "PrettyWriter.Text"; ValueData: ""; Flags: uninsdeletevalue; Tasks: openwith
Root: HKCU; Subkey: "Software\Classes\.txt\OpenWithProgids"; ValueName: "PrettyWriter.Text"; Flags: deletevalue; Check: not WizardIsTaskSelected('openwith')
Root: HKCU; Subkey: "Software\Classes\PrettyWriter.Text"; Flags: deletekey; Check: not WizardIsTaskSelected('openwith')

[Run]
Filename: "{app}\prettywriter.exe"; Description: "Launch &Pretty Writer™"; Flags: nowait postinstall skipifsilent

[Code]
function WasDesktopShortcutSelected: Boolean;
begin
  Result := GetPreviousData('DesktopShortcut', '0') = '1';
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  if WizardIsTaskSelected('desktopicon') then
    SetPreviousData(PreviousDataKey, 'DesktopShortcut', '1')
  else
    SetPreviousData(PreviousDataKey, 'DesktopShortcut', '0');
end;

procedure ViewLicense(Sender: TObject);
var
  Text: AnsiString;
begin
  ExtractTemporaryFile('PrettyWriter-License.txt');
  if LoadStringFromFile(ExpandConstant('{tmp}\PrettyWriter-License.txt'), Text) then
    MsgBox(String(Text), mbInformation, MB_OK);
end;

procedure InitializeWizard;
var
  LicenseButton: TNewButton;
begin
  LicenseButton := TNewButton.Create(WizardForm);
  LicenseButton.Parent := WizardForm;
  LicenseButton.Caption := 'View &License';
  LicenseButton.SetBounds(ScaleX(12), WizardForm.NextButton.Top,
                          ScaleX(96), WizardForm.NextButton.Height);
  LicenseButton.Anchors := [akLeft, akBottom];
  LicenseButton.OnClick := @ViewLicense;
end;
