; Addy IME v1.4.0 Installer Script (Inno Setup 6)

#define MyAppName "Addy IME"
#define MyAppVersion "1.4.0"
#define MyAppPublisher "Addy IME Project"
#define MyAppExeName "AddyIME.App.exe"
#define MyEngineExeName "AddyIME.Engine.exe"

[Setup]
AppId={{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0100}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductVersion={#MyAppVersion}.0
AppVerName={#MyAppName} v{#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
OutputDir=..\build\installer
OutputBaseFilename=AddyIME_Setup_v{#MyAppVersion}
SetupIconFile=..\assets\addy_icon.ico
WizardImageFile=..\assets\installer_wizard.bmp
WizardSmallImageFile=..\assets\installer_small.bmp
LicenseFile=..\TERMS.txt
WizardImageStretch=no
WizardStyle=modern dynamic
Compression=lzma2/normal
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=force
RestartApplications=no
RestartIfNeededByRun=no
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName} v{#MyAppVersion}

[Languages]
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
japanese.WelcomeLabel1=Addy IME v1.4.0 へようこそ
japanese.WelcomeLabel2=Addy IME は、日本語変換エンジン「Addy」を内蔵した Windows 用の日本語入力ソフトです。%n%nAddy は「Addy 辞書」と前後の言葉をもとに文節の区切りと変換候補を選びます。途中で確定した言葉やユーザー辞書も、続きの入力に生かします。%n%n変換処理はこのパソコンで行います。エンジンを別にインストールする必要はありません。%n%n「次へ」をクリックしてインストールを開始してください。

[Files]
Source: "..\build\bin\AddyIME.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\build\bin\AddyIME32.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\build\bin\AddyIME.Engine.exe"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\build\bin\AddyIME.App.exe"; DestDir: "{app}"; Flags: ignoreversion restartreplace
Source: "..\dict\addy_dict.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_dict.bin', 173228142)
Source: "..\dict\addy_en.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_en.bin', 61987069)
Source: "..\dict\addy_net.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_net.bin', 47990314)
Source: "..\dict\addy_extra.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_extra.bin', 110056754)
Source: "..\dict\addy_lm.bin"; DestDir: "{app}"; Attribs: readonly; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_lm.bin', 1332512)
Source: "..\dict\addy_stat.bin"; DestDir: "{app}"; Attribs: readonly; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_stat.bin', 56350028)
Source: "..\dict\addy_use.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_ctx.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_short.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_cues.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_span.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_examples.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_semantic.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dict\addy_glyph.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\assets\addy_icon.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\assets\addy_logo.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\assets\addy_logo_dark.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\TERMS.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Addy IME 設定・ユーザー辞書"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--settings"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME クイック語句追加"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--quick-add"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME チュートリアル"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--tutorial"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME をアンインストール"; Filename: "{uninstallexe}"

[Run]
Filename: "{sys}\regsvr32.exe"; Parameters: "/s ""{app}\AddyIME.dll"""; StatusMsg: "Addy IME (64bit) を Windows に登録しています..."; Flags: runhidden
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/s ""{app}\AddyIME32.dll"""; StatusMsg: "Addy IME (32bit) を Windows に登録しています..."; Flags: runhidden; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))
Filename: "{app}\{#MyAppExeName}"; Parameters: "--register-tip"; StatusMsg: "キーボードレイアウト一覧 (Win+Space) に Addy IME を追加しています..."; Flags: runhidden runasoriginaluser
Filename: "{app}\{#MyEngineExeName}"; StatusMsg: "内蔵の変換エンジン Addy を起動しています..."; Flags: runhidden nowait runasoriginaluser
; Finish page. First install (or the tutorial has never been opened on this PC account): the tutorial
; is offered and ticked. Later updates: the settings window is ticked as before, and the tutorial
; stays available as an unticked option. See ShouldOfferTutorial in [Code].
Filename: "{app}\{#MyAppExeName}"; Parameters: "--tutorial"; Description: "Addy IME の使い方チュートリアルを表示する（約 1 分）"; Flags: nowait postinstall skipifsilent runasoriginaluser; Check: ShouldOfferTutorial
Filename: "{app}\{#MyAppExeName}"; Parameters: "--settings"; Description: "Addy IME 設定・ユーザー辞書管理を開く"; Flags: nowait postinstall skipifsilent runasoriginaluser; Check: not ShouldOfferTutorial
Filename: "{app}\{#MyAppExeName}"; Parameters: "--tutorial"; Description: "Addy IME の使い方チュートリアルをもう一度見る"; Flags: nowait postinstall skipifsilent runasoriginaluser unchecked; Check: not ShouldOfferTutorial

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM AddyIME.Engine.exe"; Flags: runhidden; RunOnceId: "KillAddyEngine"
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM AddyIME.App.exe"; Flags: runhidden; RunOnceId: "KillAddyApp"
Filename: "{app}\{#MyAppExeName}"; Parameters: "--unregister-tip"; Flags: runhidden; RunOnceId: "UnregAddyUserTip"
Filename: "{sys}\regsvr32.exe"; Parameters: "/u /s ""{app}\AddyIME.dll"""; Flags: runhidden; RunOnceId: "UnregAddyIME64"
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/u /s ""{app}\AddyIME32.dll"""; Flags: runhidden; RunOnceId: "UnregAddyIME32"; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))

[Code]
const
  MOVEFILE_DELAY_UNTIL_REBOOT = $00000004;

function MoveFileExW(lpExistingFileName, lpNewFileName: string; dwFlags: DWORD): BOOL;
  external 'MoveFileExW@kernel32.dll stdcall';

function GetTickCount(): DWORD;
  external 'GetTickCount@kernel32.dll stdcall';

procedure CleanupOldFiles(Dir: string);
var
  FindRec: TFindRec;
begin
  if FindFirst(Dir + '\*.old_*', FindRec) then
  begin
    try
      repeat
        DeleteFile(Dir + '\' + FindRec.Name);
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
end;

procedure MoveInUseFileAside(FilePath: string);
var
  BackupPath: string;
begin
  if FileExists(FilePath) then
  begin
    if not DeleteFile(FilePath) then
    begin
      BackupPath := FilePath + '.old_' + IntToStr(GetTickCount);
      if RenameFile(FilePath, BackupPath) then
      begin
        MoveFileExW(BackupPath, '', MOVEFILE_DELAY_UNTIL_REBOOT);
      end;
    end;
  end;
end;

function ShouldInstallDictFile(FileName: string; ExpectedSize: Integer): Boolean;
var
  FullPath: string;
  CurSize: Integer;
begin
  FullPath := ExpandConstant('{app}\' + FileName);
  if not FileExists(FullPath) then
  begin
    Result := True;
    Exit;
  end;
  if FileSize(FullPath, CurSize) and (CurSize = ExpectedSize) then
  begin
    Result := False;
    Exit;
  end;
  Result := True;
end;

var
  // True when Addy IME was already installed before this setup started (= this run is an update).
  WasInstalledBefore: Boolean;

function InitializeSetup(): Boolean;
var
  UninstKey: string;
begin
  // Must be read here: the installation itself creates this key.
  UninstKey := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0100}_is1';
  WasInstalledBefore := RegKeyExists(HKLM, UninstKey) or RegKeyExists(HKLM32, UninstKey) or RegKeyExists(HKCU, UninstKey);
  Result := True;
end;

// Finish page: offer the tutorial (ticked) on a first install, and on an update as long as the
// tutorial has never been opened. AddyIME.App.exe writes the marker file when the tutorial window
// opens (AddyStorage.MarkTutorialSeen), so later updates open the settings window as before.
function ShouldOfferTutorial(): Boolean;
begin
  Result := (not WasInstalledBefore) or
            (not FileExists(ExpandConstant('{localappdata}\AddyIME\tutorial_seen.txt')));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
  AppDir: string;
begin
  NeedsRestart := False;
  Result := '';

  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM AddyIME.Engine.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM AddyIME.App.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Sleep(250);

  AppDir := ExpandConstant('{app}');
  if DirExists(AppDir) then
  begin
    CleanupOldFiles(AppDir);
    MoveInUseFileAside(AppDir + '\AddyIME.Engine.exe');
    MoveInUseFileAside(AppDir + '\AddyIME.dll');
    MoveInUseFileAside(AppDir + '\AddyIME32.dll');
    MoveInUseFileAside(AppDir + '\addy_dict.bin');
    MoveInUseFileAside(AppDir + '\addy_en.bin');
    MoveInUseFileAside(AppDir + '\addy_net.bin');
    MoveInUseFileAside(AppDir + '\addy_extra.bin');
    MoveInUseFileAside(AppDir + '\addy_stat.bin');
    MoveInUseFileAside(AppDir + '\addy_use.bin');
    MoveInUseFileAside(AppDir + '\addy_ctx.bin');
    MoveInUseFileAside(AppDir + '\addy_short.bin');
    MoveInUseFileAside(AppDir + '\addy_cues.bin');
    MoveInUseFileAside(AppDir + '\addy_span.bin');
    MoveInUseFileAside(AppDir + '\addy_examples.bin');
    MoveInUseFileAside(AppDir + '\addy_semantic.bin');
    MoveInUseFileAside(AppDir + '\addy_glyph.bin');
  end;
end;
