# Builds the release folder and zip of the Twisted Metal PC port: dist\TwistedMetal-<version>-windows-x64[.zip]
# Usage: & .\tools\make_release.ps1 [-Version 0.1.0] [-NoZip] [-Out FOLDER] [-Built FOLDER] [-LLVM FOLDER] [-Python FOLDER]
#
# A release never contains anything of the game or anything made from it: no game files, no decrypted files, no translated code (generated\), no compiled translated code
# (tmx_code.dll) and no shaders. Instead it holds what makes all that on the player's PC: the translators, the headers, a compiler (LLVM) and Python, both free to pass on.
# The check at the end (launcher\packaging\check_release.py) stops the release if anything of the game or a folder of this PC slipped in, or if a tool misses something.
#
# Before: python launcher\connect.py runtime; python launcher\build.py program [--input-layer]   (build\release: Twisted Metal.exe without game code, and bin with what it loads)
# After:  python launcher\tests\release_proof.py                                  (the whole setup and a match, with nothing but what is in the folder)
param(
  [string]$Version = '0.1.0',
  [string]$Project = (Split-Path $PSScriptRoot -Parent),
  [string]$Out = '',
  [string]$Built = '',                                               # what launcher\build.py made; default: build\release
  [string]$LauncherSource = '', [string]$RuntimeSource = '', [string]$Tools = '',      # default: launcher, runtime and tools of the project
  [string]$LLVM = 'C:\Program Files\LLVM',
  [string]$Python = (Join-Path $env:LOCALAPPDATA 'Programs\Python\Python312'),
  [switch]$NoZip
)
$ErrorActionPreference = 'Stop'
if (-not $Built) { $Built = Join-Path $Project 'build\release' }
if (-not $LauncherSource) { $LauncherSource = Join-Path $Project 'launcher' }
if (-not $RuntimeSource) { $RuntimeSource = Join-Path $Project 'runtime' }
if (-not $Tools) { $Tools = Join-Path $Project 'tools' }
$Program = Join-Path $Built 'Twisted Metal.exe'; $Include = Join-Path $RuntimeSource 'include'
$name = "TwistedMetal-$Version-windows-x64"
if (-not $Out) { $Out = Join-Path $Project "dist\$name" }
if (Test-Path -LiteralPath $Out) { throw "$Out is there already. Remove it first (this script deletes nothing)." }
function Add-Folder([string]$path) { New-Item -ItemType Directory -Force $path | Out-Null; $path }
function Copy-One([string]$from, [string]$to) { if (-not (Test-Path -LiteralPath $from)) { throw "missing: $from" }; Add-Folder (Split-Path $to -Parent) | Out-Null; Copy-Item -LiteralPath $from -Destination $to }
Add-Folder $Out | Out-Null

# One program: setup and game. Everything that is not for the player's eyes lies in subfolders; what is made on the player's PC goes into data\
Copy-One $Program (Join-Path $Out 'Twisted Metal.exe')
Copy-One (Join-Path $Built 'bin\libshaderc_shared.dll') (Join-Path $Out 'bin\libshaderc_shared.dll')
Copy-One (Join-Path $LauncherSource 'third_party\sdl3\gamecontrollerdb.txt') (Join-Path $Out 'bin\gamecontrollerdb.txt')      # controllers SDL does not know by itself
# A program that is older than its sources is not what anybody wants to give away
$from = "$LauncherSource\src", "$LauncherSource\shared", "$LauncherSource\packaging\LICENCES.txt", "$RuntimeSource\src", $Include, "$LauncherSource\overlay", "$LauncherSource\code\parts.h", "$LauncherSource\code\parts.cpp"
$newest = Get-ChildItem $from -Recurse -File | Where-Object Extension -in '.cpp', '.h', '.inc', '.txt' | Sort-Object LastWriteTime | Select-Object -Last 1
if ($newest.LastWriteTime -gt (Get-Item -LiteralPath $Program).LastWriteTime) { throw "$Program is older than $($newest.FullName): run launcher\build.py again" }
$ppu = Join-Path $Built 'ppu.exe'; $newest = Get-ChildItem (Join-Path $Tools 'ppu') -Recurse -File | Where-Object Extension -in '.cpp', '.h' | Sort-Object LastWriteTime | Select-Object -Last 1
if (-not (Test-Path -LiteralPath $ppu) -or $newest.LastWriteTime -gt (Get-Item -LiteralPath $ppu).LastWriteTime) { throw "$ppu is missing or older than $($newest.FullName): run launcher\build.py program again" }
$pack = Join-Path $LauncherSource 'packaging'
# The manifest of RecompLauncher is made from the table of options of this very program, so that RecompLauncher shows the same as the game
$options = Join-Path ([IO.Path]::GetTempPath()) "tmx_options_$PID.json"
$run = Start-Process -FilePath $Program -ArgumentList '--list-options', "`"$options`"" -Wait -PassThru
if ($run.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $options)) { throw 'the program did not list its options' }
& (Join-Path $Python 'python.exe') -B (Join-Path $pack 'make_manifest.py') $options (Join-Path $Out 'recomplauncher.json'); if ($LASTEXITCODE) { throw 'make_manifest.py failed' }
Remove-Item -LiteralPath $options
Copy-One (Join-Path $pack 'README.txt') (Join-Path $Out 'README.txt')
Set-Content -Path (Join-Path $Out 'bin\VERSION') -Value $Version -NoNewline

# The translators, and what the translated code is compiled with
$t = Join-Path $Out 'tools'
Copy-One $ppu (Join-Path $t 'ppu\ppu.exe')
foreach ($f in 'ppu\link_prx.py', 'ppu\patches.txt', 'scan\prx.py', 'scan\spu_library.py', 'scan\spu_programs.py') { Copy-One (Join-Path $Tools $f) (Join-Path $t $f) }
# The translator of the SPU programs: all its scripts and tables, so that a new one cannot be forgotten. Left out: what only counts and measures for us
Get-ChildItem (Join-Path $Tools 'spu') -File | Where-Object { $_.Extension -in '.py', '.json' -and $_.Name -notin 'census.py', 'sizes.py' } | ForEach-Object { Copy-One $_.FullName (Join-Path $t "spu\$($_.Name)") }
Add-Folder (Join-Path $t 'code\include') | Out-Null
Copy-Item -Recurse (Join-Path $Include '*') (Join-Path $t 'code\include')
foreach ($f in 'parts.h', 'module.cpp', 'prepare.txt') { Copy-One (Join-Path $LauncherSource "code\$f") (Join-Path $t "code\split\$f") }
Copy-Item -Recurse (Join-Path $LauncherSource 'code\include') (Join-Path $t 'code\split\include')
# Only when the runtime has the step: a runtime without it would start the game instead
$inside = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($Program)); $knows = $inside.Contains('TMX_SHADER_PROGRESS') -and $inside.Contains('TMX_BUILD_SHADERS')
if ($knows) { Copy-One (Join-Path $pack 'shaders.txt') (Join-Path $t 'shaders.txt') } else { Write-Host 'NOTE: this runtime cannot make shaders ahead (runtime\src\prepare.cpp is missing): the setup leaves the step out and the game makes them while it is played' }

# The compiler: LLVM's own Windows release, only what is needed (Apache 2.0 with LLVM exceptions)
Copy-One (Join-Path $LLVM 'bin\clang-cl.exe') (Join-Path $t 'llvm\bin\clang-cl.exe')
Copy-One (Join-Path $LLVM 'bin\lld-link.exe') (Join-Path $t 'llvm\bin\lld-link.exe')
$clang = Get-ChildItem (Join-Path $LLVM 'lib\clang') -Directory | Select-Object -First 1
if ($clang.Name -ne '20') { throw "LLVM 20 expected, found $($clang.Name): change the folder in launcher\code\prepare.txt too" }
$h = Add-Folder (Join-Path $t 'llvm\lib\clang\20\include')
# all headers that lie directly there; the subfolders are for other languages and graphics cards
Get-ChildItem (Join-Path $clang.FullName 'include') -File | Copy-Item -Destination $h

# Python: the program and its whole library but for tests, windows, databases, other people's packages and what fetches things from the internet (PSF licence). A list of single modules
# was too short as soon as a script wanted one more, or when one of them wanted another
$py = Add-Folder (Join-Path $t 'python')
foreach ($f in 'python.exe', 'python312.dll', 'vcruntime140.dll', 'vcruntime140_1.dll', 'LICENSE.txt') { Copy-One (Join-Path $Python $f) (Join-Path $py $f) }
Set-Content -Path (Join-Path $py 'python312._pth') -Value "Lib`r`nDLLs`r`n." -Encoding ascii
$leave = 'test', 'idlelib', 'tkinter', 'turtledemo', 'lib2to3', 'ensurepip', 'venv', 'pydoc_data', 'site-packages', 'msilib', 'sqlite3', 'curses', 'dbm', 'distutils', 'wsgiref', 'xmlrpc', '__pycache__'
$from = Join-Path $Python 'Lib'
Get-ChildItem $from -Recurse -File -Filter *.py | Where-Object { $x = $_.FullName.Substring($from.Length + 1).Split('\'); $x[0] -notin $leave -and '__pycache__' -notin $x } | ForEach-Object { Copy-One $_.FullName (Join-Path $py ('Lib\' + $_.FullName.Substring($from.Length + 1))) }
foreach ($n in '_multiprocessing.pyd', '_socket.pyd', 'select.pyd', '_queue.pyd', '_decimal.pyd', '_overlapped.pyd', '_asyncio.pyd', '_bz2.pyd', '_lzma.pyd', '_ctypes.pyd', 'libffi-8.dll', '_uuid.pyd', '_wmi.pyd', 'unicodedata.pyd') { Copy-One (Join-Path $Python "DLLs\$n") (Join-Path $py "DLLs\$n") }

# Licences
$lic = Add-Folder (Join-Path $Out 'licenses')
Copy-One (Join-Path $pack 'LICENCES.txt') (Join-Path $lic 'READ-ME-FIRST.txt')
Copy-Item (Join-Path $pack 'licenses\*') $lic
Copy-One (Join-Path $LauncherSource 'shared\LICENSE') (Join-Path $lic 'rexglue-sdk.txt')
Copy-One (Join-Path $LauncherSource 'third_party\imgui\LICENSE.txt') (Join-Path $lic 'imgui.txt')
Copy-One (Join-Path $LauncherSource 'fonts\Anton-OFL.txt') (Join-Path $lic 'Anton-font-OFL-1.1.txt')
Copy-One (Join-Path $Python 'LICENSE.txt') (Join-Path $lic 'Python.txt')

# Everything there, nothing of the game, nothing about this PC: looked at with the packed Python
& (Join-Path $py 'python.exe') -I -B -X utf8 (Join-Path $pack 'check_release.py') $Out $Project (Split-Path $LauncherSource -Parent) $Built $env:USERPROFILE $env:TEMP
if ($LASTEXITCODE) { throw "the release is not right (see above): $Out" }
# The half that every player's PC makes, with stand-ins for the translated code: it is built with what lies in the release, and its first call is made
& (Join-Path $Python 'python.exe') -B -X utf8 (Join-Path $LauncherSource 'tests\module_test.py') $Out
if ($LASTEXITCODE) { throw "the game would not start from this release (see above): $Out" }

$bytes = (Get-ChildItem $Out -Recurse -File | Measure-Object Length -Sum).Sum
"release folder: $Out ({0:N0} MB, {1} files)" -f ($bytes / 1MB), (Get-ChildItem $Out -Recurse -File).Count
if (-not $NoZip) {
  $zip = "$Out.zip"; if (Test-Path -LiteralPath $zip) { throw "$zip is there already" }
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [IO.Compression.ZipFile]::CreateFromDirectory($Out, $zip, 'Optimal', $true)
  "release zip: $zip ({0:N0} MB)" -f ((Get-Item $zip).Length / 1MB)
}
