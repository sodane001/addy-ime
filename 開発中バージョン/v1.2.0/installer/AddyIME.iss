; Addy IME v1.2.0 Installer Script (Inno Setup 6)

#define MyAppName "Addy IME"
#define MyAppVersion "1.2.0"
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
japanese.WelcomeLabel1=Addy IME v1.2.0 へようこそ
japanese.WelcomeLabel2=Addy IME は「ない語句を簡単に追加できる」次世代の日本語 IME です。%n%n【v1.2.0 の主な追加・改善（v1.1.9 からの大型アップデート）】%n・変換精度：実際に使う文章 30,000 件を 1 キーずつ仮想入力して誤変換を直し、文単位の正答率 96.5％（MS-IME 併用時）。文全体の文脈で各文節を変換%n・事前学習言語モデル（36,665 件）を内蔵し、無理な当て字・強制カタカナ・入力ミスの誤学習を解消%n・内蔵辞書を 4 辞書 1,031 万語へ拡充（日常語・固有名詞・ネット語句・流行語 2,218 語）%n・変換エンジンを約 2.5〜3.9 倍高速化%n・入力機能：予測変換、日付・時刻・単位・計算の変換、F6〜F10、確定の取り消し（Ctrl+Backspace）、2 語連想学習、Z キー記号%n・設定画面を刷新（ホーム・テーマ切替・プレリリース版の確認）%n%n「次へ」をクリックしてインストールを開始してください。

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
Source: "..\assets\addy_icon.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\assets\addy_logo.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\assets\addy_logo_dark.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\TERMS.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Addy IME 設定・ユーザー辞書"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--settings"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME クイック語句追加"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--quick-add"; IconFilename: "{app}\addy_icon.ico"
Name: "{group}\Addy IME をアンインストール"; Filename: "{uninstallexe}"

[Run]
Filename: "{sys}\regsvr32.exe"; Parameters: "/s ""{app}\AddyIME.dll"""; StatusMsg: "Addy IME (64bit) を Windows に登録しています..."; Flags: runhidden
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/s ""{app}\AddyIME32.dll"""; StatusMsg: "Addy IME (32bit) を Windows に登録しています..."; Flags: runhidden; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))
Filename: "{app}\{#MyAppExeName}"; Parameters: "--register-tip"; StatusMsg: "キーボードレイアウト一覧 (Win+Space) に Addy IME を追加しています..."; Flags: runhidden runasoriginaluser
Filename: "{app}\{#MyEngineExeName}"; StatusMsg: "Addy IME 常駐変換エンジンを起動しています..."; Flags: runhidden nowait runasoriginaluser
Filename: "{app}\{#MyAppExeName}"; Parameters: "--settings"; Description: "Addy IME 設定・ユーザー辞書管理を開く"; Flags: nowait postinstall skipifsilent runasoriginaluser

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
  end;
end;
