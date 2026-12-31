#Requires -Version 7.0
# Build with .\build.ps1 or check the staged DLL with .\build.ps1 -VerifyOnly.
# -GravNavDll checks the original mod. -InstalledDll compares a deployed patch.
[CmdletBinding()]
param(
    [switch]$VerifyOnly,
    [string]$InstalledDll,
    [string]$GravNavDll
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$root = $PSScriptRoot
$project = 'GravNav_DualSenseCompatibility'
$marker = 'GravNav DualSense Compatibility v1.0.1'
$build = Join-Path $root 'build'
$stage = Join-Path $root 'dist\SFSE\Plugins'
$dll = Join-Path $stage "$project.dll"

function Read-GravNavX64Dll {
    param([Parameter(Mandatory)][string]$Path)
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing DLL: $Path" }
    # Read the file as data. Checking a DLL should never run its code.
    $bytes = [IO.File]::ReadAllBytes((Get-Item -LiteralPath $Path).FullName)
    if ($bytes.Length -lt 64 -or [BitConverter]::ToUInt16($bytes, 0) -ne 0x5A4D) {
        throw "Invalid Windows image: $Path"
    }
    $pe = [BitConverter]::ToInt32($bytes, 60)
    if ($pe -lt 64 -or $pe -gt ($bytes.Length - 26) -or
        [BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, $pe + 4) -ne 0x8664 -or
        ([BitConverter]::ToUInt16($bytes, $pe + 22) -band 0x2000) -eq 0 -or
        [BitConverter]::ToUInt16($bytes, $pe + 24) -ne 0x20B) {
        throw "Expected a Windows x64 DLL: $Path"
    }
    return ,$bytes
}

function Test-GravNavPatch {
    param([Parameter(Mandatory)][string]$Path)
    $bytes = Read-GravNavX64Dll -Path $Path
    $ascii = [Text.Encoding]::ASCII
    $image = $ascii.GetString($bytes)
    # SFSE PluginVersionData v1, packed patch version 0x01000010, runtime 1.16.244.0.
    $header = $ascii.GetString([byte[]]@(1,0,0,0,16,0,0,1)) + $project + [char]0
    $offset = $image.IndexOf($header, [StringComparison]::Ordinal)
    if ($offset -lt 0 -or $offset -gt ($bytes.Length - 532) -or
        [BitConverter]::ToUInt32($bytes, $offset + 528) -ne 0x01100F40 -or
        !$image.Contains('SFSEPlugin_Load' + [char]0) -or
        !$image.Contains('SFSEPlugin_Version' + [char]0) -or !$image.Contains($marker)) {
        throw "Expected $marker for Starfield 1.16.244.0."
    }
    $info = [Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    if ($info.FileVersion -ne '1.0.1.0' -or $info.ProductVersion -ne '1.0.1.0' -or
        $info.FileVersionRaw -ne [version]'1.0.1.0' -or $info.ProductVersionRaw -ne [version]'1.0.1.0' -or
        $info.IsDebug -or $info.IsPreRelease -or $info.OriginalFilename -ne "$project.dll") {
        throw "Expected release file and product versions 1.0.1.0 at $Path."
    }
}

function Show-GravNavPatch {
    Test-GravNavPatch -Path $dll
    $hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    if ($InstalledDll) {
        if ((Get-FileHash -LiteralPath $InstalledDll -Algorithm SHA256).Hash -ne $hash) {
            throw 'The installed patch differs from the staged DLL.'
        }
        Write-Host 'PASS  Installed patch matches the staged DLL byte for byte.'
    }
    Write-Host "PASS  $marker | Windows x64 | File/Product 1.0.1.0"
    Write-Host "DLL     $dll"
    Write-Host "SHA256  $hash"
}

if ($GravNavDll) {
    $null = Read-GravNavX64Dll -Path $GravNavDll
    $original = (Get-FileHash -LiteralPath $GravNavDll -Algorithm SHA256).Hash
    $versions = @{
        '84985ACF0C215E5E5E78D1730CF0AFADAA2838084B4B9E8B942F2503A4568C2B' = '2.1.0'
        '4EA186DA690AE53D3A1CAE02BDF7E30B3801E3275D843F381BC32B97E7F08012' = '2.0.1'
    }
    if (!$versions.ContainsKey($original)) {
        throw "Expected original GravNav 2.1.0 or 2.0.1. Found SHA256 $original."
    }
    Write-Host "PASS  Original GravNav $($versions[$original]) | Windows x64 | SHA256 matched"
}
if ($VerifyOnly -or $InstalledDll) {
    Show-GravNavPatch
    return
}

foreach ($source in 'src\Plugin.cpp','src\Version.rc','src\GravNav201.h','src\GravNav210.h',
                   'src\Profile.h','src\Supported.h','src\Controls.h','src\Render.h','src\Prompts.h','tests\tests.cpp') {
    if (!(Test-Path -LiteralPath (Join-Path $root $source) -PathType Leaf)) {
        throw "Missing $source. Extract the complete project before building."
    }
}
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or !(Get-Command cl.exe -ErrorAction SilentlyContinue) -or
    !(Get-Command rc.exe -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path -LiteralPath $vswhere)) { throw 'Install Visual Studio C++ x64 Build Tools and a Windows SDK.' }
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -ne 0 -or !$vs) { throw 'MSVC x64 Build Tools not found.' }
    # Change directory first so cmd never has to parse a quoted Visual Studio path.
    Push-Location -LiteralPath (Join-Path $vs 'Common7\Tools')
    try {
        $lines = & $env:ComSpec /d /s /c 'call .\VsDevCmd.bat -no_logo -arch=x64 -host_arch=x64 && set'
        if ($LASTEXITCODE -ne 0) { throw 'Could not initialize the Visual Studio x64 environment.' }
    } finally {
        Pop-Location
    }
    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
        }
    }
}
foreach ($tool in 'cl.exe','rc.exe') { Get-Command $tool -CommandType Application -ErrorAction Stop | Out-Null }
New-Item -ItemType Directory -Force -Path $build | Out-Null
Push-Location -LiteralPath $build
try {
    $flags = @('/nologo','/std:c++17','/O2','/EHsc','/MT','/W4','/utf-8','/D_WIN32_WINNT=0x0A00','/D_CRT_SECURE_NO_WARNINGS')
    & cl.exe @flags "$root\tests\tests.cpp" /Fe:GravNav-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
    & (Join-Path $build 'GravNav-tests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Offline tests failed.' }
    & rc.exe /nologo /fo Version.res "$root\src\Version.rc"
    if ($LASTEXITCODE -ne 0) { throw 'Version resource compilation failed.' }
    & cl.exe @flags /GR- /LD "$root\src\Plugin.cpp" Version.res /link /MACHINE:X64 /INCREMENTAL:NO /OPT:REF /OPT:ICF "/OUT:$project.dll" Bcrypt.lib Shell32.lib User32.lib Kernel32.lib
    if ($LASTEXITCODE -ne 0) { throw 'Plugin compilation failed.' }
    $binary = Join-Path $build "$project.dll"
    Test-GravNavPatch -Path $binary
    New-Item -ItemType Directory -Path $stage -Force | Out-Null
    Copy-Item -LiteralPath $binary -Destination $dll -Force
    Show-GravNavPatch
} finally {
    Pop-Location
}
