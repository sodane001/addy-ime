; Addy IME v1.2.9 Installer Script (Inno Setup 6)

#define MyAppName "Addy IME"
#define MyAppVersion "1.2.9"
#define MyAppPublisher "Addy IME Project"
#define MyAppExeName "AddyIME.App.exe"
#define MyEngineExeName "AddyIME.Engine.exe"

[Setup]
AppId={{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0100}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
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
japanese.WelcomeLabel1=Addy IME v1.2.9 へようこそ
japanese.WelcomeLabel2=Addy IME は「ない語句を簡単に追加できる」次世代の日本語 IME です。%n%n【v1.2.9 の主な改善（v1.2.0 からのアップデート）】%n・統計変換エンジンを追加：語の頻度コストと品詞の接続コスト（約 122 万語）を使い、文全体を見て変換します（v1.2.9 で日常の語を優先）%n・前後の語で同音異義語を選ぶ共起表を追加。約 6.5 万件から約 10.8 万件に増やし、活用形や離れた語どうしにも対応。文の話題で選ぶ表（口座／講座）と、v1.2.9 で動詞を相手の種類で選ぶ規則（代わる／変わる）も追加%n・かなで打った数（にじかん→二時間）や曜日を文の流れで見分ける数詞の変換と、助詞・補助動詞の取り違え（言って／行って など）を直す文脈ルールを追加%n・表外字の語（溜まる、茹でる など）はかなで表示。v1.2.9 で常用漢字表にもとづいて判定%n・MS-IME 併用時に、MS-IME・Addy・統計モデルの 3 つを比べて誤変換を直す三者調停を追加%n・変換精度が向上（実文 30,000 件の文正答率 96.5% → 99.1%。調整に使っていない 2,797 文では 94.7%）%n・インストール完了時に使い方チュートリアルを表示%n%n「次へ」をクリックしてインストールを開始してください。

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
Source: "..\assets\addy_icon.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\assets\addy_logo.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\assets\addy_logo_dark.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\TERMS.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Addy IME 設定・ユーザー辞書"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--settings"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME クイック語句追加"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--quick-add"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME チュートリアル"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--tutorial"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME をアンインストール"; Filename: "{uninstallexe}"

[Run]
Filename: "{sys}\regsvr32.exe"; Parameters: "/s ""{app}\AddyIME.dll"""; StatusMsg: "Addy IME (64bit) を Windows に登録しています..."; Flags: runhidden
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/s ""{app}\AddyIME32.dll"""; StatusMsg: "Addy IME (32bit) を Windows に登録しています..."; Flags: runhidden; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))
Filename: "{app}\{#MyAppExeName}"; Parameters: "--register-tip"; StatusMsg: "キーボードレイアウト一覧 (Win+Space) に Addy IME を追加しています..."; Flags: runhidden runasoriginaluser
Filename: "{app}\{#MyEngineExeName}"; StatusMsg: "Addy IME 常駐変換エンジンを起動しています..."; Flags: runhidden nowait runasoriginaluser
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
  end;
end;
