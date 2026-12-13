; Addy IME v1.2.0-pre.7 Installer Script (Inno Setup 6)

#define MyAppName "Addy IME"
#define MyAppVersion "1.2.0-pre.7"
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
japanese.WelcomeLabel1=Addy IME v1.2.0-pre.7 へようこそ
japanese.WelcomeLabel2=Addy IME は「ない語句を簡単に追加できる」次世代の日本語 IME です。%n%n【v1.2.0-pre.7 の 900 万語突破＆変換エンジン強化】%n・addy_extra.bin を 760,155 語へ、addy_net.bin を 355,254 語へ大幅拡充し、内蔵総語彙 9,031,304 語（903 万語突破）を達成%n・Viterbi 文脈変換に 1 文字漢字名詞＋格助詞ルールを導入（手が痛い・目が疲れた・火をつける・木が倒れた・血が出た・歯が痛い 等を自動変換）%n・数詞＋助数詞エンジンを 65 種類超へ拡張（台・匹・頭・杯・位・勝・万円・億円・GB・TB・km・泊・曲・巻・行・通・社 等）%n・文脈同音異義語を 75+ パターンへ拡充（開ける/空ける/明ける・経つ/立つ/建つ・遣う/使う・贈る/送る・着く/就く 等）%n%n「次へ」をクリックしてインストールを開始してください。

[Files]
Source: "..\build\bin\AddyIME.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\build\bin\AddyIME32.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\build\bin\AddyIME.Engine.exe"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\build\bin\AddyIME.App.exe"; DestDir: "{app}"; Flags: ignoreversion restartreplace
Source: "..\dict\addy_dict.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_dict.bin', 173228142)
Source: "..\dict\addy_en.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_en.bin', 61987069)
Source: "..\dict\addy_net.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_net.bin', 23608496)
Source: "..\dict\addy_extra.bin"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete; Check: ShouldInstallDictFile('addy_extra.bin', 47213784)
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
