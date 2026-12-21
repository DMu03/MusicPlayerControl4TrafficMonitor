[CmdletBinding()]
param([switch]$Test)

$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $finder = Join-Path (Get-Item 'Env:ProgramFiles(x86)').Value 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (-not (Test-Path $finder)) { throw 'Install Visual Studio 2022 with Desktop development with C++.' }
        $vs = & $finder -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC x64 tools not found.' }
        Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
        Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
    }
    if ($env:VSCMD_ARG_TGT_ARCH -and $env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
        throw 'Use the x64 Native Tools command prompt.'
    }
    New-Item -ItemType Directory -Force -Path build\sdk,dist | Out-Null
    $header = 'build\sdk\PluginInterface.h'
    $revision = '02a817a069bac6bf4d263b5209d9c1b07fe2f950'
    $sha = '1760D2CDF15DA70A567BFF367E79E470A8EE6AB33084C19A0E61A50153958F9B'
    if (-not (Test-Path -LiteralPath $header)) {
        Invoke-WebRequest -UseBasicParsing -Uri "https://raw.githubusercontent.com/zhongyang219/TrafficMonitor/$revision/include/PluginInterface.h" -OutFile $header
    }
    if ((Get-FileHash $header -Algorithm SHA256).Hash -ne $sha) { throw "Unexpected SDK header hash: $header" }

    $common = @('/nologo','/std:c++20','/permissive-','/EHsc','/utf-8','/MT','/O2','/W4',
                '/DWINRT_NO_SOURCE_LOCATION','/DNOMINMAX','/DUNICODE','/D_UNICODE','/Iinclude','/Isrc','/external:Ibuild\sdk',
                '/external:W0','/Fobuild\')
    $libs = @('user32.lib','gdi32.lib','ole32.lib','oleaut32.lib','oleacc.lib','windowsapp.lib','shell32.lib')
    & rc.exe /nologo /fo build\options.res src\options.rc
    if ($LASTEXITCODE) { throw 'Options resource build failed' }
    & cl.exe @common /LD src\options.cpp build\options.res src\plugin.cpp src\engine.cpp src\player.cpp src\session_player.cpp src\qq_lyrics.cpp /link /MACHINE:X64 /OUT:build\MusicPlayerControl.dll /IMPLIB:build\MusicPlayerControl.lib @libs
    if ($LASTEXITCODE) { throw 'DLL build failed' }

    if ($Test) {
        & cl.exe @common /LD tests\fake.cpp build\options.obj build\options.res build\plugin.obj build\engine.obj /link /OUT:build\Fake.dll /IMPLIB:build\Fake.lib @libs
        if ($LASTEXITCODE) { throw 'Fake player build failed' }
        & cl.exe @common tests\host.cpp /link /OUT:build\host.exe user32.lib gdi32.lib shell32.lib
        if ($LASTEXITCODE) { throw 'Test host build failed' }
        Push-Location build
        try {
            & .\host.exe --mock
            if ($LASTEXITCODE) { throw 'Mock tests failed' }
        } finally { Pop-Location }
    }
    Copy-Item -LiteralPath 'build\MusicPlayerControl.dll' -Destination 'dist\MusicPlayerControl.dll' -Force
    Get-FileHash dist\MusicPlayerControl.dll
} finally { Pop-Location }
