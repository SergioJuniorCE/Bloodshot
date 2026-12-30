$ErrorActionPreference = 'Stop'
# Blood cannot link a resource file, so the icon goes in after the build.
function Add-Icon($exe, $ico) {
    $api = Add-Type -Name Resources -Namespace Redhanded -PassThru -MemberDefinition @'
[DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] public static extern IntPtr BeginUpdateResourceW(string file, bool clear);
[DllImport("kernel32", SetLastError = true)] public static extern bool UpdateResourceW(IntPtr update, IntPtr type, IntPtr name, ushort language, byte[] data, int size);
[DllImport("kernel32", SetLastError = true)] public static extern bool EndUpdateResourceW(IntPtr update, bool discard);
'@
    $bytes = [IO.File]::ReadAllBytes($ico)
    $update = $api::BeginUpdateResourceW($exe, $false)
    if ($update -eq [IntPtr]::Zero) { throw "Could not open $exe to add the icon" }
    # The exe's icon group is the .ico header with each 4-byte file offset replaced by a 2-byte image id.
    [byte[]]$group = $bytes[0..5]
    $ok = $true
    for ($id = 1; $id -le [BitConverter]::ToUInt16($bytes, 4); $id++) {
        $entry = 6 + 16 * ($id - 1)
        $size = [BitConverter]::ToInt32($bytes, $entry + 8)
        $start = [BitConverter]::ToInt32($bytes, $entry + 12)
        [byte[]]$image = $bytes[$start..($start + $size - 1)]
        $ok = $api::UpdateResourceW($update, 3, $id, 0, $image, $size) -and $ok
        $group += $bytes[$entry..($entry + 11)] + [BitConverter]::GetBytes([uint16]$id)
    }
    $ok = $api::UpdateResourceW($update, 14, 1, 0, $group, $group.Length) -and $ok
    if (!($api::EndUpdateResourceW($update, !$ok) -and $ok)) { throw "Could not add the icon" }
}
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
    Add-Icon "$PSScriptRoot\Redhanded.exe" "$PSScriptRoot\redhanded.ico"
    & $edit /nologo /subsystem:windows Redhanded.exe
    if ($LASTEXITCODE) { throw "GUI subsystem setup failed" }
} finally { Pop-Location }
