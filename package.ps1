# Builds the player release into out\dist:
#   Fable3Recompiled-vX.Y.Z-Windows-x64.zip  (Fable3Launcher.exe, recomplauncher.json,
#                                            README.md - the RecompLauncher / GitHub asset)
#   Fable3Launcher-X.Y.Z.exe                 (the launcher on its own)
# No game files or game code are included: the launcher recompiles the game on
# the player's PC. Usage: package.ps1 [-Sdk <staged SDK dir>]  (default out\sdk\win-amd64)
param([string]$Sdk = "")
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$launcher = Join-Path $root "launcher"
if ($Sdk) { & (Join-Path $launcher "make-payload.ps1") -Sdk $Sdk } else { & (Join-Path $launcher "make-payload.ps1") }
Push-Location (Join-Path $launcher "Fable3Launcher")
dotnet publish -c Release -o (Join-Path $root "out\launcher") -r win-x64 --self-contained true `
  -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true
$code = $LASTEXITCODE
Pop-Location
if ($code -ne 0) { throw "dotnet publish failed" }

$csproj = [xml](Get-Content (Join-Path $launcher "Fable3Launcher\Fable3Launcher.csproj"))
$version = ($csproj.Project.PropertyGroup | Where-Object { $_.Version } | Select-Object -First 1).Version
$name = "Fable3Recompiled-v$version-Windows-x64"
$dist = Join-Path $root "out\dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$exe = Join-Path $root "out\launcher\Fable3Launcher.exe"
Copy-Item $exe (Join-Path $dist "Fable3Launcher-$version.exe") -Force

$zip = Join-Path $dist "$name.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
# ZipFile with "/" separators (Compress-Archive on PowerShell 5.1 writes "\",
# which RecompLauncher and Linux read as one flat file name).
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
try {
  $files = @{ "Fable3Launcher.exe" = $exe;
              "setup.sh" = (Join-Path $root "setup.sh");
              "build-linux.sh" = (Join-Path $root "build-linux.sh");
              "run-linux.sh" = (Join-Path $root "run-linux.sh");
              "recomplauncher.json" = (Join-Path $root "recomplauncher.json");
              "README.md" = (Join-Path $root "README.md");
              "CMakeLists.txt" = (Join-Path $root "CMakeLists.txt");
              "fable_3_manifest.toml" = (Join-Path $root "fable_3_manifest.toml");
              "fable3_switch_tables.toml" = (Join-Path $root "fable3_switch_tables.toml");
              "LICENSE.rexglue-xenia" = (Join-Path $root "LICENSE.rexglue-xenia");
              "tools/extract_xiso.py" = (Join-Path $root "tools/extract_xiso.py");
              "tools/test_extract_xiso.py" = (Join-Path $root "tools/test_extract_xiso.py");
              "tools/apply_ptbr.py" = (Join-Path $root "tools/apply_ptbr.py");
              "tools/translation/babel.py" = (Join-Path $root "tools/translation/babel.py");
              "translation/pt-br.json.gz" = (Join-Path $root "translation/pt-br.json.gz");
              "thirdparty/rexglue-sdk-fable3.patch" = (Join-Path $root "thirdparty/rexglue-sdk-fable3.patch") }
  foreach ($entry in $files.Keys) {
    [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $files[$entry], "$name/$entry",
      [IO.Compression.CompressionLevel]::Optimal) | Out-Null
  }
  foreach ($dir in @("src", "include", "thirdparty")) {
    Get-ChildItem (Join-Path $root $dir) -File -Recurse |
      Where-Object { $_.Name -ne "rexglue-sdk-fable3.patch" -and $_.FullName -notlike "*\ffmpeg-overlay-build\*" -and $_.FullName -notlike "*/ffmpeg-overlay-build/*" } |
      ForEach-Object {
        $rel = $_.FullName.Substring($root.Length).TrimStart('\', '/').Replace('\', '/')
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $_.FullName, "$name/$rel",
          [IO.Compression.CompressionLevel]::Optimal) | Out-Null
      }
  }
} finally { $archive.Dispose() }

Get-ChildItem $dist | Where-Object { $_.Name -like "*$version*" } |
  ForEach-Object { "{0,-48} {1,8:N1} MB" -f $_.Name, ($_.Length / 1MB) }
