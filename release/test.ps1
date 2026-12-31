# Runs build\Papyre.exe on Windows and checks opening, typing, saving, and
# what it remembers. It resets Papyre's settings, so it only runs on GitHub's
# machines unless you pass -Force.
param([switch]$Force)
$ErrorActionPreference = 'Stop'
if (-not $env:GITHUB_ACTIONS -and -not $Force) { throw 'This resets your Papyre settings. Pass -Force to run it anyway.' }

Add-Type -Namespace Win -Name Api -MemberDefinition @'
public struct RECT { public int Left, Top, Right, Bottom; }
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string cls, string title);
[DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
[DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool repaint);
[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
[DllImport("user32.dll")] public static extern bool IsZoomed(IntPtr h);
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
'@

$exe = "$(Split-Path $PSScriptRoot)\build\Papyre.exe"
$key = 'HKCU:\Software\Papyre'
$file = Join-Path ([IO.Path]::GetTempPath()) 'papyre-test.txt'
$CMD_SAVE = 102; $CMD_WRAP = 400   # from src\app.h
$zero = [IntPtr]::Zero

function Check($what, $got, $want) {
    if ("$got" -cne "$want") { throw "FAILED: $what. Got '$got', expected '$want'" }
    Write-Host "ok: $what"
}
function Open {
    $p = Start-Process $exe "`"$file`"" -PassThru
    foreach ($i in 1..100) {
        Start-Sleep -Milliseconds 100
        $p.Refresh()
        if ($p.HasExited) { throw "Papyre exited early with code $($p.ExitCode)" }
        if ($p.MainWindowTitle -like '*papyre-test.txt - Papyre') { return $p }
    }
    throw "No Papyre window. The title was '$($p.MainWindowTitle)'"
}
function Close($p) {
    [Win.Api]::PostMessageW($p.MainWindowHandle, 0x10, $zero, $zero) | Out-Null
    if (-not $p.WaitForExit(10000)) { $p.Kill(); throw 'Papyre did not close' }
}
function Place($h) {
    $r = New-Object Win.Api+RECT
    [Win.Api]::GetWindowRect($h, [ref]$r) | Out-Null
    "$($r.Left),$($r.Top),$($r.Right),$($r.Bottom)"
}

if (Test-Path $key) { Remove-Item $key -Recurse }
[IO.File]::WriteAllText($file, "ol$([char]0xE1)`r`n")

$p = Open
$h = $p.MainWindowHandle
$edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
foreach ($c in 'Hi '.ToCharArray()) { [Win.Api]::SendMessageW($edit, 0x102, [IntPtr][int]$c, $zero) | Out-Null }
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]$CMD_SAVE, $zero) | Out-Null
Check 'typing and saving' ([IO.File]::ReadAllText($file)) "Hi ol$([char]0xE1)`r`n"
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]$CMD_WRAP, $zero) | Out-Null
Check 'word wrap is stored' (Get-ItemProperty $key).WordWrap 1
[Win.Api]::MoveWindow($h, 120, 90, 700, 500, $true) | Out-Null
Close $p

$p = Open
$h = $p.MainWindowHandle
Check 'window place is remembered' (Place $h) '120,90,820,590'
$edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
Check 'word wrap is remembered' ([Win.Api]::SendMessageW($edit, 2269, $zero, $zero)) 1   # SCI_GETWRAPMODE

$second = Open
$place = (Place $second.MainWindowHandle).Split(',')
if ([int]$place[0] -le 120 -or [int]$place[1] -le 90) { throw "FAILED: the second window opened at $place" }
Write-Host 'ok: a second window is cascaded'
Close $second

[Win.Api]::ShowWindow($h, 3) | Out-Null
Close $p
$p = Open
$h = $p.MainWindowHandle
Check 'maximized is remembered' ([Win.Api]::IsZoomed($h)) $true
[Win.Api]::ShowWindow($h, 9) | Out-Null
Start-Sleep -Milliseconds 500
Check 'un-maximizing returns to the same place' (Place $h) '120,90,820,590'
Close $p

Remove-Item $key -Recurse
Remove-Item $file
Write-Host 'All tests passed'
