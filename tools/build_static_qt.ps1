<#
.SYNOPSIS
    Builds the static Qt that the single-exe Scandisko (build.ps1 -Variant static) needs.

.DESCRIPTION
    Downloads qtbase's source from download.qt.io, checks its SHA-256 against
    the one pinned below, configures it with the options below (static Qt and
    static MSVC runtime, only what Scandisko uses), builds it and installs it to
    <QtRoot>\msvc2022_64_static, where build.ps1 looks. Does nothing when that
    folder already holds a Qt.

    Takes 15 to 60 minutes, depending on the machine. The release workflow
    (.github/workflows/release.yml) runs it when its stored copy of this Qt is
    missing or was built by an older version of this script.

.PARAMETER Version
    Qt version. Its source's SHA-256 must be in $sourceSha256 below.

.PARAMETER QtRoot
    Where to install: <QtRoot>\msvc2022_64_static. Default: $env:SCANDISKO_QT_ROOT,
    else C:\Qt\<Version> (as for build.ps1).

.PARAMETER WorkDir
    Where the download and the build go. Default: $env:TEMP\scandisko-qt-<Version>.
    At most 60 characters: deeper, MSVC can't open Qt's object files.
    The build folder is deleted after a successful install; the download is kept.

.EXAMPLE
    tools\build_static_qt.ps1
    tools\build.ps1 -Variant static
#>
[CmdletBinding()]
param(
    [string]$Version = '6.11.1',
    [string]$QtRoot,
    [string]$WorkDir
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest is many times slower with it

# SHA-256 of qtbase-everywhere-src-<version>.tar.xz. Add a line to build another
# version: compare the archive's MD5 with md5sums.txt next to it on download.qt.io,
# then take its SHA-256.
$sourceSha256 = @{
    '6.11.1' = 'd9594a31228aa23ad6b531719a29b45f0f3989fe6c136d45767ea179f233c1ac'
}

# Static Qt and static MSVC runtime, Release, and none of the Qt modules or
# features Scandisko doesn't use. timezone: its zone-name tables alone are 3.9 MB
# of the exe, and Scandisko shows no time zones.
$configureOptions = @(
    '-static', '-static-runtime', '-release',
    '-nomake', 'examples', '-nomake', 'tests',
    '-no-feature-sql', '-no-feature-testlib', '-no-feature-printsupport',
    '-no-feature-concurrent', '-no-feature-dbus', '-no-feature-timezone'
)

if (-not $sourceSha256.ContainsKey($Version)) { throw "No SHA-256 pinned for Qt ${Version}: add it to `$sourceSha256" }
if (-not $QtRoot) {
    if ($env:SCANDISKO_QT_ROOT) { $QtRoot = $env:SCANDISKO_QT_ROOT } else { $QtRoot = "C:\Qt\$Version" }
}
if (-not $WorkDir) { $WorkDir = Join-Path $env:TEMP "scandisko-qt-$Version" }
# Qt's object files sit up to ~200 characters deep in the build folder, and MSVC
# fails past 260 ("C1083: Cannot open compiler generated file: ''").
$WorkDir = [IO.Path]::GetFullPath($WorkDir)
if ($WorkDir.Length -gt 60) { throw "WorkDir $WorkDir is too long for MSVC's paths: use one of at most 60 characters" }
$prefix = Join-Path $QtRoot 'msvc2022_64_static'

if (Test-Path (Join-Path $prefix 'lib\cmake\Qt6')) {
    Write-Host "Static Qt is already at $prefix" -ForegroundColor Green
    return
}

function Invoke-Native {
    param([string]$Exe, [string[]]$Arguments)
    Write-Host "> $Exe $($Arguments -join ' ')" -ForegroundColor DarkGray
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$(Split-Path -Leaf $Exe) failed with exit code $LASTEXITCODE" }
}

. (Join-Path $PSScriptRoot 'vs_env.ps1')

New-Item -ItemType Directory -Force $WorkDir | Out-Null

# Download (once) and check the source.
$name = "qtbase-everywhere-src-$Version"
$archive = Join-Path $WorkDir "$name.tar.xz"
$series = ($Version -split '\.')[0..1] -join '.'
if (-not (Test-Path $archive)) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    # official_releases holds the current releases; older ones move to archive.
    $urls = @("https://download.qt.io/official_releases/qt/$series/$Version/submodules/$name.tar.xz",
              "https://download.qt.io/archive/qt/$series/$Version/submodules/$name.tar.xz")
    foreach ($url in $urls) {
        Write-Host "Downloading $url"
        try { Invoke-WebRequest -Uri $url -OutFile "$archive.part" -UseBasicParsing; break }
        catch { Write-Host "  failed: $($_.Exception.Message)" }
    }
    if (-not (Test-Path "$archive.part")) { throw "Could not download $name.tar.xz" }
    Move-Item -Force "$archive.part" $archive
}
$actual = (Get-FileHash -Algorithm SHA256 $archive).Hash.ToLowerInvariant()
if ($actual -ne $sourceSha256[$Version]) {
    Remove-Item -Force $archive
    throw "$name.tar.xz has SHA-256 $actual, expected $($sourceSha256[$Version]); deleted it"
}

# Extract afresh: a half-extracted tree from an interrupted run would build wrong.
$source = Join-Path $WorkDir $name
if (Test-Path $source) { Remove-Item -Recurse -Force $source }
Write-Host "Extracting $name.tar.xz"
Invoke-Native "$env:SystemRoot\System32\tar.exe" @('-xf', $archive, '-C', $WorkDir)

Import-VsEnvironment

$build = Join-Path $WorkDir 'build'
if (Test-Path $build) { Remove-Item -Recurse -Force $build }
New-Item -ItemType Directory $build | Out-Null
Push-Location $build
try {
    Invoke-Native (Join-Path $source 'configure.bat') (@('-prefix', $prefix) + $configureOptions)
    Invoke-Native 'cmake' @('--build', '.', '--parallel')
    Invoke-Native 'cmake' @('--install', '.')
} finally {
    Pop-Location
}

Remove-Item -Recurse -Force $build, $source
Write-Host "Done: static Qt $Version at $prefix" -ForegroundColor Green
