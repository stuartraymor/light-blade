; Light Blade setup. Compiled by build.ps1 with Inno Setup 6.7.4 (free).
; A small program that downloads the packed game from the GitHub release, checks every part against its
; SHA-256 hash and unpacks it. If the parts lie beside the setup file, it uses those and needs no internet.
#ifndef Manifest
  #define Manifest "manifest.iss"
#endif
#include Manifest
; manifest.iss gives GameVersion, BaseUrl, UnpackedBytes and FillParts. make-manifest.ps1 writes it.

[Setup]
AppId={{6B1E7C52-5B0C-4D0E-9C64-2E1F3A9D7B41}
AppName=Light Blade
AppVersion={#GameVersion}
AppVerName=Light Blade {#GameVersion}
AppPublisher=Stuart Raymor
AppPublisherURL=https://github.com/stuartraymor/light-blade
AppSupportURL=https://github.com/stuartraymor/light-blade/issues
AppUpdatesURL=https://github.com/stuartraymor/light-blade/releases/latest
VersionInfoVersion={#GameVersion}
VersionInfoDescription=Light Blade Setup
VersionInfoProductName=Light Blade
OutputBaseFilename=LightBlade-Setup
; The game writes its saves beside itself, so it goes in the person's own programs folder, without administrator rights.
PrivilegesRequired=lowest
DefaultDirName={autopf}\Light Blade
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0.17763
ArchiveExtraction=full
Compression=lzma2/max
SetupMutex=LightBladeSetup
SetupLogging=yes
CloseApplications=no
DirExistsWarning=no
DisableWelcomePage=yes
; Also shown for an update: its button starts the download.
DisableDirPage=no
DisableProgramGroupPage=yes
DisableReadyPage=yes
ShowLanguageDialog=no
SetupIconFile=art\LightBlade.ico
UninstallDisplayIcon={app}\LightBlade.ico
UninstallDisplayName=Light Blade
UninstallDisplaySize={#UnpackedBytes}
WizardStyle=modern dark hidebevels includetitlebar
WizardSizePercent=140
WizardResizable=no
WizardBackColor=#0d0f14
WizardBackImageFile=art\back-sunset.png
WizardImageFile=
WizardSmallImageFile=

[Messages]
SetupWindowTitle=Light Blade
SetupAppTitle=Light Blade
WizardSelectDir=Ready to install
WizardInstalling=Installing
FinishedHeadingLabel=Light Blade is ready
FinishedLabel=The first start takes a few minutes, while your graphics card gets ready. After that it is quicker.%nAlt+F4 leaves the game.
FinishedLabelNoIcons=The first start takes a few minutes, while your graphics card gets ready. After that it is quicker.%nAlt+F4 leaves the game.
ClickFinish=

[Files]
Source: "art\LightBlade.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "art\back-gate.png"; Flags: dontcopy noencryption
Source: "art\back-street.png"; Flags: dontcopy noencryption
Source: "art\back-moor.png"; Flags: dontcopy noencryption
Source: "art\back-forest.png"; Flags: dontcopy noencryption
Source: "art\back-sunset.png"; Flags: dontcopy noencryption
Source: "{code:FirstPart}"; DestDir: "{app}"; ExternalSize: {#UnpackedBytes}; Flags: external extractarchive recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
; An update replaces the game's own files. The saves are in LightBlade\Saved and stay.
Type: filesandordirs; Name: "{app}\LightBlade\Content"; Check: GameIsHere
Type: filesandordirs; Name: "{app}\LightBlade\SourceAssets"; Check: GameIsHere
Type: filesandordirs; Name: "{app}\Engine"; Check: GameIsHere

[Icons]
; The faster launcher is a small command file. Minimised, its window stays out of sight.
Name: "{autoprograms}\Light Blade"; Filename: "{app}\LightBlade.exe"; WorkingDir: "{app}"; IconFilename: "{app}\LightBlade.ico"; Comment: "Play Light Blade"
Name: "{autoprograms}\Light Blade (faster)"; Filename: "{app}\Play faster.bat"; WorkingDir: "{app}"; IconFilename: "{app}\LightBlade.ico"; Comment: "Fewer details, for a slower PC"; Flags: runminimized
Name: "{autodesktop}\Light Blade"; Filename: "{app}\LightBlade.exe"; WorkingDir: "{app}"; IconFilename: "{app}\LightBlade.ico"; Comment: "Play Light Blade"; Check: WantsDesktop

[Code]
const
  GameExe = '\LightBlade\Binaries\Win64\LightBlade.exe';
  KeepFolder = '\Setup downloads';
  Spare = 1073741824;

var
  PartName, PartHash: TArrayOfString;
  PartSize: array of Int64;
  PartsFolder: String;
  Page: TOutputProgressWizardPage;
  PauseButton: TNewButton;
  DesktopCheck, PlayCheck: TNewCheckBox;
  SpaceLabel: TNewStaticText;
  Stopping, Ready: Boolean;
  TotalBytes, DoneBytes, RunStartBytes: Int64;
  RunStart, LastShown, LastBack: DWORD;
  BackNumber: Integer;

function GetTickCount: DWORD; external 'GetTickCount@kernel32.dll stdcall';

procedure AddPart(const Name, Size, Hash: String);
var
  N: Integer;
begin
  N := GetArrayLength(PartName);
  SetArrayLength(PartName, N + 1); SetArrayLength(PartSize, N + 1); SetArrayLength(PartHash, N + 1);
  PartName[N] := Name; PartSize[N] := StrToInt64(Size); PartHash[N] := Hash;
  TotalBytes := TotalBytes + PartSize[N];
end;

#include Manifest

function FirstPart(Param: String): String;
begin
  Result := AddBackslash(PartsFolder) + PartName[0];
end;

function GameIsHere: Boolean;
begin
  Result := FileExists(ExpandConstant('{app}') + GameExe);
end;

function WantsDesktop: Boolean;
begin
  Result := DesktopCheck.Checked;
end;

function Small(const N: Int64): Integer;
begin
  Result := StrToInt(IntToStr(N));
end;

{ A number with one decimal, from ten times that number. }
function Tenths(const N: Int64): String;
begin
  Result := IntToStr(N / 10) + '.' + IntToStr(N mod 10);
end;

function Bytes(const N: Int64): String;
begin
  if N >= 1073741824 then
    Result := Tenths(N * 10 / 1073741824) + ' GB'
  else
    Result := IntToStr(N / 1048576) + ' MB';
end;

function FoundSize(const F: TFindRec): Int64;
var
  High: Int64;
begin
  High := F.SizeHigh;
  Result := F.SizeLow;
  Result := Result + High * 65536 * 65536;
end;

function SizeOnDisk(const Name: String): Int64;
var
  F: TFindRec;
begin
  Result := -1;
  if FindFirst(Name, F) then begin
    Result := FoundSize(F);
    FindClose(F);
  end;
end;

{ --- Room on the drive --- }

function OldGameBytes(const Folder: String): Int64;
var
  F: TFindRec;
begin
  Result := 0;
  if FindFirst(Folder + '\LightBlade\Content\Paks\*', F) then
    try
      repeat
        if F.Attributes and FILE_ATTRIBUTE_DIRECTORY = 0 then Result := Result + FoundSize(F);
      until not FindNext(F);
    finally
      FindClose(F);
    end;
end;

function PartsBesideSetup: Boolean;
var
  I: Integer;
begin
  Result := True;
  for I := 0 to GetArrayLength(PartName) - 1 do
    if SizeOnDisk(ExpandConstant('{src}\') + PartName[I]) <> PartSize[I] then Result := False;
end;

function BytesNeeded(const Folder: String): Int64;
var
  I: Integer;
begin
  Result := StrToInt64('{#UnpackedBytes}') - OldGameBytes(Folder);
  if Result < 0 then Result := 0;
  Result := Result + Spare;
  if not PartsBesideSetup then
    for I := 0 to GetArrayLength(PartName) - 1 do
      if SizeOnDisk(Folder + KeepFolder + '\' + PartName[I]) <> PartSize[I] then Result := Result + PartSize[I];
end;

function FreeBytes(Folder: String; var Free: Int64): Boolean;
var
  Total: Int64;
begin
  while (Folder <> '') and not DirExists(Folder) and (ExtractFileDir(Folder) <> Folder) do
    Folder := ExtractFileDir(Folder);
  Result := GetSpaceOnDisk64(Folder, Free, Total);
end;

procedure ShowSpace(Sender: TObject);
var
  Free, Need: Int64;
  I: Integer;
  Left: Int64;
  Line: String;
begin
  Need := BytesNeeded(RemoveBackslashUnlessRoot(WizardForm.DirEdit.Text));
  if PartsBesideSetup then
    Line := 'No download needed.'
  else begin
    Left := TotalBytes;
    for I := 0 to GetArrayLength(PartName) - 1 do
      if SizeOnDisk(RemoveBackslashUnlessRoot(WizardForm.DirEdit.Text) + KeepFolder + '\' + PartName[I]) = PartSize[I] then Left := Left - PartSize[I];
    Line := 'Download: ' + Bytes(TotalBytes);
    if Left < TotalBytes then Line := Line + ', ' + Bytes(Left) + ' still to go';
    Line := Line + '.';
  end;
  Line := Line + '  Free space needed: ' + Bytes(Need);
  if FreeBytes(WizardForm.DirEdit.Text, Free) then Line := Line + ' (this drive has ' + Bytes(Free) + ').';
  SpaceLabel.Caption := Line + #13#10 + 'Plays on 64-bit Windows 10 or 11 with a DirectX 12 graphics card and 16 GB of memory.';
end;

{ --- The look --- }

procedure ShowBack(const Name: String);
var
  Images: TArrayOfGraphic;
begin
  if WizardSilent then Exit;
  try
    ExtractTemporaryFile(Name);
    SetArrayLength(Images, 1);
    Images[0] := TPngImage.Create;
    try
      Images[0].LoadFromFile(ExpandConstant('{tmp}\') + Name);
      WizardSetBackImage(Images, True, True, 255);
    finally
      Images[0].Free;
    end;
  except
    Log('Picture not shown: ' + GetExceptionMessage);
  end;
end;

procedure Place(const C: TControl; const Left, Top, Width: Integer);
begin
  C.SetBounds(Left, Top, Width, C.Height);
end;

procedure PauseClick(Sender: TObject);
begin
  Stopping := True;
  PauseButton.Enabled := False;
  PauseButton.Caption := 'Pausing...';
end;

procedure InitializeWizard;
var
  F: TWizardForm;
  Left, Width, Head, Body, Bottom: Integer;
begin
  FillParts;
  F := WizardForm;
  Left := ScaleX(40);
  Width := F.ClientWidth - 2 * Left;
  Head := F.ClientHeight * 55 div 100;
  Body := Head + ScaleY(34);
  Bottom := F.OuterNotebook.Height;

  { The picture has the upper half; words and buttons sit on the dark lower half. }
  F.MainPanel.Height := Body;
  F.PageNameLabel.Font.Size := 14;
  F.PageNameLabel.Font.Style := [];
  F.PageNameLabel.Height := ScaleY(28);
  Place(F.PageNameLabel, Left, Head, Width);
  F.PageDescriptionLabel.Visible := False;
  F.InnerNotebook.SetBounds(Left, Body, Width, Bottom - Body);

  F.SelectDirBitmapImage.Visible := False;
  F.SelectDirLabel.Visible := False;
  F.DiskSpaceLabel.Visible := False;
  F.SelectDirBrowseLabel.AutoSize := False;
  F.SelectDirBrowseLabel.Height := ScaleY(16);
  F.SelectDirBrowseLabel.Caption := 'Folder';
  Place(F.SelectDirBrowseLabel, 0, 0, Width);
  F.DirEdit.Top := ScaleY(19);
  F.DirBrowseButton.Top := F.DirEdit.Top - (F.DirBrowseButton.Height - F.DirEdit.Height) div 2;

  DesktopCheck := TNewCheckBox.Create(F);
  DesktopCheck.Parent := F.SelectDirPage;
  DesktopCheck.Caption := 'Put a shortcut on the desktop';
  DesktopCheck.Checked := True;
  DesktopCheck.SetBounds(0, F.DirEdit.Top + F.DirEdit.Height + ScaleY(10), Width, ScaleY(18));

  SpaceLabel := TNewStaticText.Create(F);
  SpaceLabel.Parent := F.SelectDirPage;
  SpaceLabel.AutoSize := False;
  SpaceLabel.WordWrap := True;
  SpaceLabel.SetBounds(0, DesktopCheck.Top + DesktopCheck.Height + ScaleY(10), Width, ScaleY(36));
  F.DirEdit.OnChange := @ShowSpace;

  { Setup's own list for this does not draw well over a picture. }
  PlayCheck := TNewCheckBox.Create(F);
  PlayCheck.Parent := F.FinishedPage;
  PlayCheck.Caption := 'Play Light Blade now';
  PlayCheck.Checked := True;
  PlayCheck.SetBounds(Left, Head + ScaleY(84), Width, ScaleY(18));

  Page := CreateOutputProgressPage('Downloading Light Blade', '');
  PauseButton := TNewButton.Create(F);
  PauseButton.Parent := Page.Surface;
  PauseButton.SetBounds(0, Page.ProgressBar.Top + Page.ProgressBar.Height + ScaleY(12), ScaleX(100), F.NextButton.Height);
  PauseButton.OnClick := @PauseClick;
end;

procedure PlaceFinish;
var
  F: TWizardForm;
  Left, Width, Head: Integer;
begin
  F := WizardForm;
  Left := ScaleX(40);
  Width := F.ClientWidth - 2 * Left;
  Head := F.ClientHeight * 55 div 100;
  F.WizardBitmapImage2.Visible := False;
  F.FinishedHeadingLabel.AutoSize := False;
  F.FinishedHeadingLabel.Font.Size := 14;
  F.FinishedHeadingLabel.Font.Style := [];
  F.FinishedHeadingLabel.SetBounds(Left, Head, Width, ScaleY(28));
  F.FinishedLabel.AutoSize := False;
  F.FinishedLabel.SetBounds(Left, Head + ScaleY(36), Width, ScaleY(36));
  F.NextButton.Left := F.CancelButton.Left + F.CancelButton.Width - F.NextButton.Width;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectDir then begin
    ShowSpace(nil);
    if FileExists(RemoveBackslashUnlessRoot(WizardDirValue) + GameExe) then begin
      WizardForm.PageNameLabel.Caption := 'Ready to update';
      WizardForm.NextButton.Caption := 'Update';
    end else
      WizardForm.NextButton.Caption := 'Install';
    WizardForm.ActiveControl := WizardForm.NextButton;
  end else if CurPageID = wpFinished then begin
    ShowBack('back-sunset.png');
    PlaceFinish;
  end;
end;

{ --- Getting and checking the parts --- }

procedure ShowProgress(const Bytes_: Int64);
var
  Now_, Passed: DWORD;
  Speed, Seconds: Int64;
  Rest: String;
begin
  Now_ := GetTickCount;
  if Now_ - LastShown < 400 then Exit;
  LastShown := Now_;
  Page.SetProgress(Small(Bytes_ * 1000 / TotalBytes), 1000);
  Rest := '';
  Passed := Now_ - RunStart;
  if (Passed > 3000) and (Bytes_ > RunStartBytes) then begin
    Speed := (Bytes_ - RunStartBytes) * 1000 / Passed;
    if Speed > 0 then begin
      Seconds := (TotalBytes - Bytes_) / Speed;
      Rest := Tenths(Speed * 10 / 1048576) + ' MB a second';
      if Seconds >= 5400 then
        Rest := Rest + ', about ' + IntToStr((Seconds + 1800) / 3600) + ' hours left'
      else if Seconds >= 90 then
        Rest := Rest + ', about ' + IntToStr((Seconds + 30) / 60) + ' minutes left'
      else
        Rest := Rest + ', about a minute left';
    end;
  end;
  Page.SetText(Bytes(Bytes_) + ' of ' + Bytes(TotalBytes), Rest);
  if Now_ - LastBack > 25000 then begin
    LastBack := Now_;
    BackNumber := (BackNumber + 1) mod 4;
    case BackNumber of
      0: ShowBack('back-gate.png');
      1: ShowBack('back-street.png');
      2: ShowBack('back-moor.png');
      3: ShowBack('back-forest.png');
    end;
  end;
end;

function OnDownload(const Url, FileName: String; const Progress, ProgressMax: Int64): Boolean;
begin
  ShowProgress(DoneBytes + Progress);
  Result := not Stopping;
end;

function PartIsGood(const Name: String; const I: Integer): Boolean;
begin
  Result := False;
  if SizeOnDisk(Name) <> PartSize[I] then Exit;
  try
    Result := CompareText(GetSHA256OfFile(Name), PartHash[I]) = 0;
  except
    Log(GetExceptionMessage);
  end;
  if not Result then Log('Hash does not match: ' + Name);
end;

function AllGood(const Folder: String): Boolean;
var
  I, N: Integer;
begin
  Result := True;
  N := GetArrayLength(PartName);
  for I := 0 to N - 1 do begin
    Page.SetText('Checking the game files', Format('Part %d of %d', [I + 1, N]));
    Page.SetProgress(I, N);
    if not PartIsGood(AddBackslash(Folder) + PartName[I], I) then begin
      Result := False;
      Exit;
    end;
  end;
end;

{ One part, with a few tries of its own. Error is empty after success or a pause. }
function GetPart(const Folder: String; const I: Integer; var Error: String): Boolean;
var
  Try_: Integer;
  Temp, Target: String;
begin
  Result := False;
  Temp := ExpandConstant('{tmp}\') + PartName[I];
  Target := AddBackslash(Folder) + PartName[I];
  for Try_ := 1 to 4 do begin
    Error := '';
    try
      DownloadTemporaryFile('{#BaseUrl}' + PartName[I], PartName[I], PartHash[I], @OnDownload);
      DeleteFile(Target);
      if not RenameFile(Temp, Target) then begin
        if not FileCopy(Temp, Target, False) then RaiseException('The downloaded part could not be saved in ' + Folder + '.');
        DeleteFile(Temp);
      end;
      Result := True;
      Exit;
    except
      if Stopping then Exit;
      Error := GetExceptionMessage;
      Log(Format('%s, try %d: %s', [PartName[I], Try_, Error]));
      Page.SetText('The connection dropped. Trying again...', '');
      Sleep(1500 * Try_);
    end;
  end;
end;

function GetAllParts(const Folder: String): Boolean;
var
  I: Integer;
  Error: String;
begin
  Result := False;
  DoneBytes := 0;
  if not ForceDirectories(Folder) then begin
    SuppressibleMsgBox('Setup cannot write in this folder. Please choose another one, for example the one it suggested.', mbError, MB_OK, IDOK);
    Exit;
  end;
  RunStart := GetTickCount; LastBack := RunStart - 25000; RunStartBytes := 0;
  for I := 0 to GetArrayLength(PartName) - 1 do begin
    if SizeOnDisk(AddBackslash(Folder) + PartName[I]) = PartSize[I] then begin
      Page.SetText('Checking what is already downloaded', '');
      if PartIsGood(AddBackslash(Folder) + PartName[I], I) then begin
        DoneBytes := DoneBytes + PartSize[I];
        RunStart := GetTickCount; RunStartBytes := DoneBytes;
        Continue;
      end;
    end;
    while not GetPart(Folder, I, Error) do begin
      if Stopping then Exit;
      if SuppressibleMsgBox('The download stopped. Please check your internet connection, then choose Retry.' + #13#10#13#10 +
        'What is already downloaded is kept.', mbError, MB_RETRYCANCEL, IDCANCEL) <> IDRETRY then Exit;
      RunStart := GetTickCount; RunStartBytes := DoneBytes;
    end;
    DoneBytes := DoneBytes + PartSize[I];
  end;
  Result := True;
end;

function GameRuns(const Folder: String): Boolean;
var
  S: TFileStream;
begin
  Result := False;
  if not FileExists(Folder + GameExe) then Exit;
  try
    S := TFileStream.Create(Folder + GameExe, fmOpenReadWrite or fmShareExclusive);
    S.Free;
  except
    Result := True;
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Folder: String;
  Free, Need: Int64;
begin
  Result := True;
  if (CurPageID <> wpSelectDir) or Ready then Exit;
  Result := False;
  Folder := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  while GameRuns(Folder) do
    if SuppressibleMsgBox('Light Blade is running. Please close it first, then choose Retry.', mbError, MB_RETRYCANCEL, IDCANCEL) <> IDRETRY then Exit;
  Need := BytesNeeded(Folder);
  if FreeBytes(Folder, Free) and (Free < Need) then begin
    SuppressibleMsgBox('There is not enough room on this drive. Light Blade needs ' + Bytes(Need) + ' while it installs, and ' + Bytes(Free) + ' is free.' + #13#10#13#10 +
      'Please make room, or choose a folder on another drive.', mbError, MB_OK, IDOK);
    Exit;
  end;
  Stopping := False;
  PauseButton.Enabled := True;
  PauseButton.Caption := 'Pause';
  LastShown := 0;
  Page.SetText('', '');
  Page.SetProgress(0, 1000);
  Page.Show;
  try
    PauseButton.Visible := False;
    if PartsBesideSetup then begin
      PartsFolder := ExpandConstant('{src}');
      Result := AllGood(PartsFolder);
    end;
    if not Result then begin
      PauseButton.Visible := True;
      PartsFolder := Folder + KeepFolder;
      Result := GetAllParts(PartsFolder);
    end;
  finally
    Page.Hide;
  end;
  Ready := Result;
  if not Result then begin
    if Stopping then WizardForm.PageNameLabel.Caption := 'Download paused';
    WizardForm.NextButton.Caption := 'Continue';
    ShowSpace(nil);
  end;
end;

{ Nothing is removed or unpacked unless every part is there and checked. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if Ready then Result := '' else Result := 'The game files are not complete. Please start Setup again.';
end;

{ --- After unpacking --- }

function NeedsWindowsParts: Boolean;
var
  Installed: Cardinal;
begin
  Result := not (RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', Installed) and (Installed = 1));
end;

procedure InstallWindowsParts;
var
  Folder, Name: String;
  Code: Integer;
begin
  if not NeedsWindowsParts then Exit;
  Folder := ExpandConstant('{app}\Engine\Extras\Redist\en-us\');
  Name := Folder + 'vc_redist.x64.exe';
  if not FileExists(Name) then Name := Folder + 'UEPrereqSetup_x64.exe';
  if not FileExists(Name) then begin Log('No installer for the Windows parts.'); Exit; end;
  WizardForm.StatusLabel.Caption := 'Installing the Microsoft parts that the game needs. Windows may ask for permission.';
  WizardForm.FilenameLabel.Caption := '';
  if not ShellExec('runas', Name, '/install /quiet /norestart', '', SW_SHOW, ewWaitUntilTerminated, Code) then
    Log('The Windows parts were not installed. The game asks for them again at its start.')
  else
    Log(Format('Windows parts: %d', [Code]));
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Code: Integer;
begin
  if (CurStep = ssDone) and not WizardSilent and PlayCheck.Checked then
    ShellExec('', ExpandConstant('{app}\LightBlade.exe'), '', ExpandConstant('{app}'), SW_SHOWNORMAL, ewNoWait, Code);
  if CurStep = ssPostInstall then begin
    DelTree(ExpandConstant('{app}') + KeepFolder, True, True, True);
    InstallWindowsParts;
  end;
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if (CurPageID = wpSelectDir) then Confirm := False;
end;

{ --- Uninstalling --- }

function InitializeUninstall: Boolean;
begin
  Result := True;
  while Result and GameRuns(ExpandConstant('{app}')) do
    Result := SuppressibleMsgBox('Light Blade is running. Please close it first, then choose Retry.', mbError, MB_RETRYCANCEL, IDCANCEL) = IDRETRY;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  App, Saved: String;
begin
  if CurUninstallStep <> usPostUninstall then Exit;
  App := ExpandConstant('{app}');
  Saved := App + '\LightBlade\Saved';
  DelTree(App + KeepFolder, True, True, True);
  if DirExists(Saved + '\SaveGames') and
    (SuppressibleMsgBox('Keep your saved journey, for the next time you install Light Blade?', mbConfirmation, MB_YESNO, IDYES) = IDYES) then begin
    DelTree(Saved + '\Logs', True, True, True);
    DelTree(Saved + '\Crashes', True, True, True);
  end else
    DelTree(Saved, True, True, True);
  { The game leaves a small settings file here. }
  DelTree(App + '\Engine\Saved', True, True, True);
  RemoveDir(App + '\Engine');
  RemoveDir(App + '\LightBlade');
  RemoveDir(App);
end;
