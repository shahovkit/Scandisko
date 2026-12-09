<#
.SYNOPSIS
    Configures and builds Scandisko on Windows (MSVC), and runs its checks.

.DESCRIPTION
    Sets up the Visual Studio x64 build environment (vcvars64.bat, found with
    vswhere), configures the variant's build folder with Ninja if needed, and
    builds it. Each variant has its own folder:

      release    build-msvc    dynamic Qt, Release
      static     build-static  static Qt and runtime: one Scandisko.exe, no DLLs
      dev        build-dev     dynamic Qt, Release, SCANDISKO_DEV_TOOLS=ON
      coverage   build-cov     dynamic Qt, instrumented (SCANDISKO_COVERAGE=ON)

    The executable is <folder>\Scandisko.exe. Runs in Windows PowerShell 5.1
    and PowerShell 7.

.PARAMETER Variant
    release (default), static, dev or coverage.

.PARAMETER Check
    Build the `check` target too: format-check, the structure rules, clang-tidy,
    Cppcheck, the tests and the coverage floors (the static Qt has no Qt Test:
    no tests or coverage there).

.PARAMETER Target
    Build this target instead of the default one (e.g. format, tidy, coverage).

.PARAMETER Deploy
    After building, copy the Qt DLLs next to the executable (windeployqt).
    Not for the static variant, which needs none.

.PARAMETER Clean
    Delete the variant's build folder first.

.PARAMETER QtRoot
    The folder holding Qt's msvc2022_64 and msvc2022_64_static installs (the
    static one comes from tools\build_static_qt.ps1).
    Default: $env:SCANDISKO_QT_ROOT, else C:\Qt\6.11.1.

.EXAMPLE
    tools\build.ps1                      # release build
    tools\build.ps1 -Check               # release build, then every check
    tools\build.ps1 -Variant static      # the single-exe build for sharing
    tools\build.ps1 -Target format       # reformat the sources
#>
[CmdletBinding()]
param(
    [ValidateSet('release', 'static', 'dev', 'coverage')]
    [string]$Variant = 'release',
    [switch]$Check,
    [string]$Target,
    [switch]$Deploy,
    [switch]$Clean,
    [string]$QtRoot
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot

if (-not $QtRoot) {
    if ($env:SCANDISKO_QT_ROOT) { $QtRoot = $env:SCANDISKO_QT_ROOT } else { $QtRoot = 'C:\Qt\6.11.1' }
}

$variants = @{
    release  = @{ Dir = 'build-msvc'; Qt = 'msvc2022_64'; Options = @('-DCMAKE_BUILD_TYPE=Release') }
    static   = @{ Dir = 'build-static'; Qt = 'msvc2022_64_static'
                  Options = @('-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded') }
    dev      = @{ Dir = 'build-dev'; Qt = 'msvc2022_64'
                  Options = @('-DCMAKE_BUILD_TYPE=Release', '-DSCANDISKO_DEV_TOOLS=ON') }
    coverage = @{ Dir = 'build-cov'; Qt = 'msvc2022_64'
                  Options = @('-DCMAKE_BUILD_TYPE=RelWithDebInfo', '-DSCANDISKO_COVERAGE=ON') }
}
$config = $variants[$Variant]
$buildDir = Join-Path $repo $config.Dir
$qtDir = Join-Path $QtRoot $config.Qt

function Invoke-Native {
    param([string]$Exe, [string[]]$Arguments)
    Write-Host "> $Exe $($Arguments -join ' ')" -ForegroundColor DarkGray
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$(Split-Path -Leaf $Exe) failed with exit code $LASTEXITCODE" }
}

# Import-VsEnvironment: the x64 MSVC environment from vcvars64.bat.
. (Join-Path $PSScriptRoot 'vs_env.ps1')

if (-not (Test-Path (Join-Path $qtDir 'lib\cmake\Qt6'))) { throw "No Qt at $qtDir (set -QtRoot or SCANDISKO_QT_ROOT)" }
Import-VsEnvironment

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Deleting $buildDir"
    Remove-Item -Recurse -Force $buildDir
}

# Configure: always, so a changed option or Qt path takes effect (CMake keeps
# the rest of its cache and is quick when nothing changed).
$configure = @('-G', 'Ninja', '-S', $repo, '-B', $buildDir, "-DCMAKE_PREFIX_PATH=$($qtDir -replace '\\', '/')") + $config.Options
Invoke-Native 'cmake' $configure

$build = @('--build', $buildDir)
if ($Target) { $build += @('--target', $Target) }
Invoke-Native 'cmake' $build

if ($Check) { Invoke-Native 'cmake' @('--build', $buildDir, '--target', 'check') }

if ($Deploy) {
    if ($Variant -eq 'static') {
        Write-Host 'The static build needs no deployment.'
    } else {
        Invoke-Native (Join-Path $qtDir 'bin\windeployqt6.exe') @('--release', '--no-translations', (Join-Path $buildDir 'Scandisko.exe'))
    }
}

Write-Host "Done: $(Join-Path $buildDir 'Scandisko.exe')" -ForegroundColor Green
