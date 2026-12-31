# Makes the release zip from build\Papyre.exe. Run build.ps1 first.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$app = Get-Content "$root\src\app.h" -Raw
$name = [regex]::Match($app, '(?m)^#define APP_NAME "(.+?)"').Groups[1].Value
$version = [regex]::Match($app, '(?m)^#define APP_VERSION "(.+?)"').Groups[1].Value

$dir = "$root\build\$name-$version"
$zip = "$dir-windows-x64.zip"
if (Test-Path $dir) { Remove-Item $dir -Recurse }
New-Item -ItemType Directory $dir | Out-Null
Copy-Item "$root\build\$name.exe" $dir
foreach ($file in 'LICENSE.txt', 'THIRD-PARTY-NOTICES.txt', 'release\README.txt') {
    $text = [IO.File]::ReadAllText("$root\$file") -replace "`r?`n", "`r`n"
    [IO.File]::WriteAllText("$dir\$(Split-Path $file -Leaf)", $text)
}
Compress-Archive $dir $zip -Force
Write-Host "Done: $zip"
