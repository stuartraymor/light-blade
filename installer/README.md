# The installer

`LightBlade-Setup.exe` is a small program, made with [Inno Setup](https://jrsoftware.org/isinfo.php) 6.7.4. It downloads the packed game from the same GitHub release, checks each part against its SHA-256 hash and unpacks it.

- One page to start: folder, desktop shortcut, **Install**.
- The download can be paused. Finished parts are kept, so a dropped connection costs at most one part of 500 MB.
- If the game's parts lie in the same folder as the setup file, it uses those and needs no internet.
- It installs for the current person only and needs no administrator rights. Windows asks for permission only if Microsoft's Visual C++ parts are missing.
- An update replaces the game and keeps the saves. Uninstalling asks whether to keep them.
- It is not signed, so Windows may say "Windows protected your PC". Choose **More info**, then **Run anyway**.

## Making a release

1. Pack the contents of the `Playable` folder, without `LightBlade\Saved`, with 7-Zip: `7z a -v500m LightBlade-win64.7z *`. This gives `LightBlade-win64.7z.001`, `.002` and so on.
2. `make-manifest.ps1 -Parts <folder with the parts> -UnpackedBytes <size of the unpacked game> -Version 0.2.0` writes `manifest.iss`.
3. `build.ps1` makes `Output\LightBlade-Setup.exe`.
4. Put the setup file and all parts in the release with the tag `v0.2.0`. The setup file carries the hashes of exactly these parts, so make it again whenever they change.

## Testing

`test\test.ps1` tries everything with a small stand-in game on a clean Windows machine, and saves a picture of each page. GitHub runs it for every change in this folder.

`test\release.ps1` downloads and installs the public release on a clean Windows machine. GitHub runs it when a release is published.

The pictures come from the game. `art\make_art.py` draws them and the icon; the lettering is Cinzel (SIL Open Font License 1.1).
