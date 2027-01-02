# Builds the program with MSVC, into the build folder.
# Every command is printed before it runs, and all compiler output is shown.
# The same commands are listed in README.md, to run by hand.

$ErrorActionPreference = 'Stop'

function Run([string]$exe, [string[]]$arguments) {
    Write-Host "`n> $exe $($arguments -join ' ')" -ForegroundColor Cyan
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$exe failed with exit code $LASTEXITCODE" }
}

$start = Get-Location
try {
    Set-Location $PSScriptRoot
    $name = (Select-String -Path src\app.h -Pattern '^#define APP_NAME "(.+)"').Matches[0].Groups[1].Value

    Write-Host "`n[1/5] MSVC environment" -ForegroundColor Green
    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64') {
        Write-Host 'Already loaded in this window.'
    } else {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (-not (Test-Path $vswhere)) { throw 'Visual Studio Build Tools were not found. See README.md.' }
        $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'The MSVC C++ tools were not found. See README.md.' }
        $devShell = "$vs\Common7\Tools\Launch-VsDevShell.ps1"
        Write-Host "> & `"$devShell`" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation" -ForegroundColor Cyan
        & $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }

    Write-Host "`n[2/5] Scintilla (slow the first time, skipped when nothing changed)" -ForegroundColor Green
    New-Item -ItemType Directory -Force build, scintilla\bin | Out-Null
    Set-Location scintilla\win32
    Run nmake @('/nologo', '-f', 'scintilla.mak', '..\bin\libscintilla.lib')
    Set-Location $PSScriptRoot

    Write-Host "`n[3/5] Lexilla, for syntax highlighting (skipped when nothing changed)" -ForegroundColor Green
    New-Item -ItemType Directory -Force lexilla\bin | Out-Null
    Set-Location lexilla
    Run nmake @('/nologo', '-f', 'build.mak')
    Set-Location $PSScriptRoot

    Write-Host "`n[4/5] Icons, menu and version info" -ForegroundColor Green
    Run rc @('/nologo', '/fo', 'build\app.res', 'res\app.rc')

    Write-Host "`n[5/5] $name" -ForegroundColor Green
    Run cl @(
        '/nologo', '/O2', '/GL', '/MT', '/EHsc', '/std:c++17', '/utf-8', '/DNDEBUG',
        '/Iscintilla\include', '/Ilexilla\include', '/Ilexilla\lexlib', 'src\main.cpp', 'src\spell.cpp', 'src\recent.cpp', 'src\fileicon.cpp',
        'src\highlight.cpp', 'src\languages.cpp', 'src\markdown.cpp', 'src\comment.cpp', 'build\app.res', 'scintilla\bin\libscintilla.lib', 'lexilla\bin\lexilla.lib',
        '/Fo:build\', "/Fe:build\$name.exe",
        '/link', '/LTCG', '/OPT:REF', '/OPT:ICF', '/SUBSYSTEM:WINDOWS',
        'user32.lib', 'gdi32.lib', 'imm32.lib', 'ole32.lib', 'oleaut32.lib', 'comdlg32.lib', 'shell32.lib', 'advapi32.lib'
    )

    $size = (Get-Item "build\$name.exe").Length
    Write-Host ("`nDone: build\$name.exe ({0:N0} bytes)" -f $size) -ForegroundColor Green
} finally {
    Set-Location $start
}
