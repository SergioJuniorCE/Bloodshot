$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $edit = (Get-Command editbin.exe -ErrorAction SilentlyContinue).Source
    if (!$edit) {
        $edit = Get-Item "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*\bin\Hostx64\x64\editbin.exe" |
            Select-Object -Last 1 -ExpandProperty FullName
    }
    if (!$edit) { throw "Install Visual Studio C++ tools to get editbin.exe" }
    $version = [regex]::Match((Get-Content package.blood -Raw), 'version: "([^"]+)"').Groups[1].Value
    if (!(Select-String -Path main.blood -Pattern "const VERSION: str = `"$version`"" -SimpleMatch -Quiet)) { throw "main.blood and package.blood have different versions" }
    blood pkg fetch
    if ($LASTEXITCODE) { throw "Package download failed" }
    blood check
    if ($LASTEXITCODE) { throw "Blood check failed" }
    blood test
    if ($LASTEXITCODE) { throw "Blood tests failed" }
    clang.exe -DUNICODE -D_UNICODE -std=c++17 smoke.cpp -luser32 -lgdi32 -lgdiplus -ldwmapi -lshell32 -lole32 -lmsimg32 -ladvapi32 -lwinmm -o smoke.exe
    if ($LASTEXITCODE) { throw "Smoke test build failed" }
    .\smoke.exe
    if ($LASTEXITCODE) { throw "Smoke test failed" }
    blood build -o Redhanded.exe
    if ($LASTEXITCODE) { throw "Build failed" }
    & $edit /nologo /subsystem:windows Redhanded.exe
    if ($LASTEXITCODE) { throw "GUI subsystem setup failed" }
} finally { Pop-Location }
