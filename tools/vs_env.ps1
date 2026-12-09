<#
.SYNOPSIS
    Import-VsEnvironment: the x64 MSVC build environment in this PowerShell.

.DESCRIPTION
    Dot-source it (. "$PSScriptRoot\vs_env.ps1"), then call Import-VsEnvironment.
    It finds Visual Studio 2022 (or its Build Tools) with vswhere, runs
    vcvars64.bat and copies the environment it sets into this process: cl,
    link, the Windows SDK, and the cmake and ninja that ship with Visual Studio.
    Does nothing when that environment is already set up.

    Used by build.ps1 and build_static_qt.ps1.
#>

function Import-VsEnvironment {
    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64') { return }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found: install Visual Studio 2022 or its Build Tools" }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
    if (-not $vs) { throw "No Visual Studio with the x64 C++ tools found" }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    $lines = & cmd.exe /c "`"$vcvars`" >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) { throw "$vcvars failed" }
    foreach ($line in $lines) {
        $eq = $line.IndexOf('=')
        if ($eq -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0, $eq), $line.Substring($eq + 1)) }
    }
}
