param([string]$Bin, [switch]$Test)
$ErrorActionPreference = 'Stop'
if ($Bin) { $env:Path = (Resolve-Path $Bin).Path + ';' + $env:Path }
function Invoke-BuildStep {
    $tool, $params = $args
    & $tool @params
    if ($LASTEXITCODE -ne 0) { throw "$tool failed ($LASTEXITCODE)" }
}
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build,dist | Out-Null
    Push-Location src
    try { Invoke-BuildStep windres.exe res.rc -O coff -o ../build/res.o } finally { Pop-Location }
    $libs = '-ltaskschd -lwtsapi32 -lshlwapi -lshell32 -lpdh -lole32 -loleaut32 -lwbemuuid -luuid -liphlpapi -ldwmapi -ladvapi32 -lws2_32 -ldnsapi -lgdi32 -static'.Split(' ')
    $flags = '-std=c11 -DRM_GDI_TEXT -O2 -municode -Wall -Wextra'.Split(' ')
    $sources = (Get-ChildItem src/*.c).FullName
    $delay = 'pdh.dll','DNSAPI.dll','WTSAPI32.dll','dwmapi.dll','OLEAUT32.dll' | ForEach-Object { "-Wl,--delayload=$_" }
    Invoke-BuildStep clang.exe @flags @delay -s -mwindows @sources build/res.o -o dist/ResourceMonitor.exe @libs
    Push-Location sensor
    try { Invoke-BuildStep windres.exe ryzen.rc -O coff -o ../build/ryzen.o } finally { Pop-Location }
    Invoke-BuildStep clang.exe @flags -s -mwindows sensor/ryzen.c build/ryzen.o -o dist/RyzenTemp.exe -lshell32 -static
    Copy-Item third_party/pawnio/COPYING dist/COPYING-PawnIO.txt -Force
    if ($Test) {
        Invoke-BuildStep clang.exe -std=c11 -O2 -Wall -Wextra -static tests/util_tests.c src/util.c -o build/util_tests.exe
        Invoke-BuildStep clang.exe @flags @delay tests/architecture.c src/util.c build/res.o -o build/architecture.exe @libs
        Invoke-BuildStep ./build/util_tests.exe
        Invoke-BuildStep ./build/architecture.exe
    }
} finally { Pop-Location }
