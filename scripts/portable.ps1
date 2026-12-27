# Optional, local Windows x64 toolchain. No persistent PATH changes.
$ErrorActionPreference = 'Stop'
$tools = (New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot "../../.tools")).FullName
Push-Location $tools
try {
    if (-not ((Test-Path 'pkgs/cmake/data/bin/cmake.exe') -and (Test-Path 'pkgs/bin/ninja.exe'))) {
        python -m pip install --only-binary=:all: --no-warn-script-location --no-cache-dir `
            --target pkgs cmake==3.31.6 ninja==1.11.1.4
        if ($LASTEXITCODE -ne 0) { throw 'CMake/Ninja installation failed.' }
    }
    $llvm = 'llvm-mingw-20250114-ucrt-x86_64'
    if (-not (Test-Path "$llvm/bin/clang++.exe")) {
        $uri = "https://github.com/mstorsjo/llvm-mingw/releases/download/20250114/$llvm.zip"
        curl.exe --ssl-revoke-best-effort -fLsS --retry 2 -o llvm.zip $uri
        if ($LASTEXITCODE -ne 0) { throw 'LLVM-MinGW download failed.' }
        if ((Get-FileHash llvm.zip).Hash -ne '9395D95C089611E6CD728C9A07219FFC5AC706E0C719833A2F7E64A706A81541') {
            throw 'Unexpected SHA256 for LLVM-MinGW.'
        }
        tar.exe -xf llvm.zip
        if ($LASTEXITCODE -ne 0) { throw 'LLVM-MinGW extraction failed.' }
    }

} finally {
    Pop-Location
}

$env:PATH = "$tools\pkgs\cmake\data\bin;$tools\pkgs\bin;$tools\llvm-mingw-20250114-ucrt-x86_64\bin;$env:PATH"
$env:CC = "clang"
$env:CXX = "clang++"
$env:TEMP = $env:TMP = (New-Item -ItemType Directory -Path "$tools\tmp" -Force).FullName
$env:CMAKE_TOOLCHAIN_FILE = "$PSScriptRoot\llvm.cmake"

