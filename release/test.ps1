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
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetMenuStringW(IntPtr menu, int item, System.Text.StringBuilder s, int max, uint flags);
delegate bool Each(IntPtr h, IntPtr l);
[DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, Each each, IntPtr l);
[DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, System.Text.StringBuilder s, int max);
public static IntPtr FindEdit(IntPtr box) {
    IntPtr found = IntPtr.Zero;
    EnumChildWindows(box, (h, l) => {
        var s = new System.Text.StringBuilder(50);
        GetClassNameW(h, s, 50);
        if (s.ToString() != "Edit" || !IsWindowVisible(h)) return true;
        found = h;
        return false;
    }, IntPtr.Zero);
    return found;
}
[DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
[DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
[DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageW")] public static extern IntPtr SendTextW(IntPtr h, uint m, IntPtr w, string l);
[DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
[DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int at);
[DllImport("user32.dll")] public static extern bool IsZoomed(IntPtr h);
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
'@

$exe = "$(Split-Path $PSScriptRoot)\build\Papyre.exe"
$key = 'HKCU:\Software\Papyre'
$file = Join-Path ([IO.Path]::GetTempPath()) 'papyre-test.txt'
$CMD_SAVE = 102; $CMD_WRAP = 400; $CMD_SPELLING = 401; $CMD_FONT = 402   # from src\app.h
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


# Spelling
function SendKeys($text) { foreach ($c in $text.ToCharArray()) { [Win.Api]::SendMessageW($edit, 0x102, [IntPtr][int]$c, $zero) | Out-Null } }
function Sci($m, $w = 0, $l = 0) { [int][Win.Api]::SendMessageW($edit, $m, [IntPtr]$w, [IntPtr]$l) }
function Marked($at) { Sci 2507 8 $at }                    # SCI_INDICATORVALUEAT
function WaitMarked($at) { foreach ($i in 1..100) { if (Marked $at) { return 1 }; Start-Sleep -Milliseconds 100 }; 0 }
[IO.File]::WriteAllText($file, "I recieve this`r`n")
$p = Open
$h = $p.MainWindowHandle
$edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
[Win.Api]::PostMessageW($h, 0x111, [IntPtr]$CMD_SPELLING, $zero) | Out-Null
Check 'a misspelled word is underlined' (WaitMarked 3) 1
Check 'a correct word is not' (Marked 11) 0
Check 'spelling is stored' (Get-ItemProperty $key).Spelling 1
Sci 2025 16 | Out-Null                                    # SCI_GOTOPOS, the last line
SendKeys 'Some wrng'
Start-Sleep -Milliseconds 1200
Check 'nothing is checked before Enter or punctuation' (Marked 22) 0
SendKeys '.'
Check 'the check waits after the trigger' (Marked 22) 0
Check 'then it runs' (WaitMarked 22) 1
SendKeys ' More, hel'
Start-Sleep -Milliseconds 1500
Check 'a half-typed word is not underlined' (Marked 33) 0
Sci 2025 5 | Out-Null                                     # into "recieve"
# On a slow machine the menu opens before Windows has the suggestions, so it may take another try
foreach ($try in 1..3) {
    [Win.Api]::PostMessageW($h, 0x7B, $edit, [IntPtr]-1) | Out-Null
    $menu = $zero
    foreach ($i in 1..50) { Start-Sleep -Milliseconds 100; $menu = [Win.Api]::FindWindowExW($zero, $zero, '#32768', $null); if ($menu -ne $zero) { break } }
    $first = New-Object Text.StringBuilder 100
    [Win.Api]::GetMenuStringW([Win.Api]::SendMessageW($menu, 0x1E1, $zero, $zero), 0, $first, 100, 0x400) | Out-Null
    if ($first.ToString() -ne 'No suggestions' -or $try -eq 3) { break }
    Write-Host 'the suggestions took over a second, trying again'
    [Win.Api]::PostMessageW($h, 0x100, [IntPtr]0x1B, $zero) | Out-Null     # Esc
    Start-Sleep -Milliseconds 1000
}
Check 'right-click offers the correction' $first.ToString() 'receive'
foreach ($k in 0x28, 0x0D) { [Win.Api]::PostMessageW($h, 0x100, [IntPtr]$k, $zero) | Out-Null; Start-Sleep -Milliseconds 300 }
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]$CMD_SAVE, $zero) | Out-Null
Check 'choosing it corrects the word' ([IO.File]::ReadAllText($file)) "I receive this`r`nSome wrng. More, hel"
Close $p
$p = Open
$edit = [Win.Api]::FindWindowExW($p.MainWindowHandle, $zero, 'Scintilla', $null)
Start-Sleep -Milliseconds 1500
Check 'nothing runs at launch' (Marked 22) 0
Sci 2025 0 | Out-Null
SendKeys "`r"
Check 'Enter checks the screen' (WaitMarked 24) 1
[Win.Api]::SendMessageW($p.MainWindowHandle, 0x111, [IntPtr]$CMD_SPELLING, $zero) | Out-Null
Check 'switching it off removes the underlines' (Marked 24) 0
Check 'and is stored' (Get-ItemProperty $key).Spelling 0
[Win.Api]::SendMessageW($p.MainWindowHandle, 0x111, [IntPtr]$CMD_SAVE, $zero) | Out-Null
Close $p

# Adding a word stays in the Windows dictionary, so only on GitHub's machines
if ($env:GITHUB_ACTIONS) {
    [IO.File]::WriteAllText($file, "Zorblat met Zorblat`r`n")
    $p = Open
    $h = $p.MainWindowHandle
    $edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
    [Win.Api]::PostMessageW($h, 0x111, [IntPtr]$CMD_SPELLING, $zero) | Out-Null
    Check 'an unknown name is underlined' (WaitMarked 2) 1
    Sci 2025 2 | Out-Null
    [Win.Api]::PostMessageW($h, 0x7B, $edit, [IntPtr]-1) | Out-Null
    $menu = $zero
    foreach ($i in 1..50) { Start-Sleep -Milliseconds 100; $menu = [Win.Api]::FindWindowExW($zero, $zero, '#32768', $null); if ($menu -ne $zero) { break } }
    $items = [Win.Api]::SendMessageW($menu, 0x1E1, $zero, $zero)
    foreach ($i in 0..6) {
        [Win.Api]::PostMessageW($h, 0x100, [IntPtr]0x28, $zero) | Out-Null
        Start-Sleep -Milliseconds 200
        $s = New-Object Text.StringBuilder 100
        [Win.Api]::GetMenuStringW($items, $i, $s, 100, 0x400) | Out-Null
        if ($s.ToString() -eq 'Add to Dictionary') { break }
    }
    Check 'right-click offers the dictionary' $s.ToString() 'Add to Dictionary'
    [Win.Api]::PostMessageW($h, 0x100, [IntPtr]0x0D, $zero) | Out-Null
    foreach ($i in 1..30) { Start-Sleep -Milliseconds 100; if (-not (Marked 2)) { break } }
    Check 'the added word loses its underline' (Marked 2) 0
    Check 'everywhere on screen' (Marked 14) 0
    Close $p
    $p = Open
    $edit = [Win.Api]::FindWindowExW($p.MainWindowHandle, $zero, 'Scintilla', $null)
    Sci 2025 21 | Out-Null
    SendKeys 'Zorblat wrng.'
    Check 'after reopening, other mistakes are found' (WaitMarked 30) 1
    Check 'and the added word is still known' (Marked 23) 0
    [Win.Api]::SendMessageW($p.MainWindowHandle, 0x111, [IntPtr]$CMD_SPELLING, $zero) | Out-Null
    [Win.Api]::SendMessageW($p.MainWindowHandle, 0x111, [IntPtr]$CMD_SAVE, $zero) | Out-Null
    Close $p
}

# Recent files
function FileMenu($h) {
    $m = [Win.Api]::GetSubMenu([Win.Api]::GetMenu($h), 0)
    [Win.Api]::SendMessageW($h, 0x117, $m, $zero) | Out-Null   # WM_INITMENUPOPUP
    $lines = foreach ($i in 0..9) {
        $s = New-Object Text.StringBuilder 300
        if ([Win.Api]::GetMenuStringW($m, 700 + $i, $s, 300, 0)) { $s.ToString() }
    }
    , @($lines)
}
function WaitTitle($p, $want) { foreach ($i in 1..50) { $p.Refresh(); if ($p.MainWindowTitle -ceq $want) { break }; Start-Sleep -Milliseconds 100 }; $p.MainWindowTitle }
Remove-ItemProperty $key Recent
$dir = Join-Path $env:SystemDrive 'papyre-recent'
$deep = "$dir\a folder with quite a long name\another one that is long too"
New-Item -ItemType Directory -Force $deep | Out-Null
$main = $file
$files = @(1..11 | ForEach-Object { "$dir\r$_.txt" }) + "$deep\R&D notes.txt"
foreach ($file in $files) {
    [IO.File]::WriteAllText($file, (Split-Path $file -Leaf))
    $p = Start-Process $exe "`"$file`"" -PassThru
    WaitTitle $p "$file - Papyre" | Out-Null
    Close $p
}
$p = Start-Process $exe -PassThru
Check 'an empty window' (WaitTitle $p 'Untitled - Papyre') 'Untitled - Papyre'
$h = $p.MainWindowHandle
$menu = FileMenu $h
Check 'ten recent files are kept' $menu.Count 10
Check 'the newest is first, with a shortened path' $menu[0] "$env:SystemDrive\...\another one that is long too\R&&D notes.txt"
Check 'the next one is whole' $menu[1] "$dir\r11.txt"
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]700, $zero) | Out-Null
Check 'a recent file opens in an empty window' (WaitTitle $p "$($files[11]) - Papyre") "$($files[11]) - Papyre"
FileMenu $h | Out-Null
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]701, $zero) | Out-Null
Check 'and in place of a saved file' (WaitTitle $p "$dir\r11.txt - Papyre") "$dir\r11.txt - Papyre"
Check 'it moves to the top' (FileMenu $h)[0] "$dir\r11.txt"
$edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
SendKeys 'unsaved '
FileMenu $h | Out-Null
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]702, $zero) | Out-Null
$other = $null
foreach ($i in 1..50) { Start-Sleep -Milliseconds 100; $other = Get-Process Papyre | Where-Object Id -ne $p.Id; if ($other -and $other.MainWindowTitle -like '*r10.txt*') { break } }
Check 'with unsaved text, it opens in a new window' $other.MainWindowTitle "$dir\r10.txt - Papyre"
Check 'and the unsaved text stays' (WaitTitle $p "*$dir\r11.txt - Papyre") "*$dir\r11.txt - Papyre"
Close $other
Remove-Item "$dir\r9.txt"
$at = (FileMenu $h).IndexOf("$dir\r9.txt")
[Win.Api]::PostMessageW($h, 0x111, [IntPtr](700 + $at), $zero) | Out-Null
$box = $zero
foreach ($i in 1..50) { Start-Sleep -Milliseconds 100; $box = [Win.Api]::FindWindowExW($zero, $zero, '#32770', 'Papyre'); if ($box -ne $zero) { break } }
if ($box -eq $zero) { throw 'FAILED: no message about the missing file' }
[Win.Api]::PostMessageW($box, 0x10, $zero, $zero) | Out-Null
Start-Sleep -Milliseconds 500
Check 'a missing file leaves the list' (FileMenu $h).Contains("$dir\r9.txt") $false
$p.Kill(); $p.WaitForExit()
$file = $main
Remove-Item $dir -Recurse

# Names given in the Save dialog
function SaveAs($h, $command, $name) {
    [Win.Api]::PostMessageW($h, 0x111, [IntPtr]$command, $zero) | Out-Null
    $box = $zero; $field = $zero
    foreach ($i in 1..100) {
        Start-Sleep -Milliseconds 100
        $box = [Win.Api]::FindWindowExW($zero, $zero, '#32770', 'Save As')
        if ($box -eq $zero) { continue }
        $field = [Win.Api]::FindEdit($box)
        if ($field -ne $zero) { break }
    }
    if ($field -eq $zero) { throw 'FAILED: no Save dialog' }
    Start-Sleep -Milliseconds 700
    [Win.Api]::SendMessageW($field, 0xB1, $zero, [IntPtr]-1) | Out-Null     # EM_SETSEL, all of it
    [Win.Api]::SendTextW($field, 0xC2, $zero, $name) | Out-Null             # EM_REPLACESEL, like typing
    Start-Sleep -Milliseconds 300
    [Win.Api]::PostMessageW($box, 0x111, [IntPtr]1, $zero) | Out-Null
    foreach ($i in 1..50) { Start-Sleep -Milliseconds 100; if ([Win.Api]::FindWindowExW($zero, $zero, '#32770', 'Save As') -eq $zero) { break } }
}
$dir = Join-Path $env:SystemDrive 'papyre-save'
New-Item -ItemType Directory -Force $dir | Out-Null
$p = Start-Process $exe -PassThru
WaitTitle $p 'Untitled - Papyre' | Out-Null
$h = $p.MainWindowHandle
SaveAs $h $CMD_SAVE "$dir\note"
Check 'a new file gets .txt' (WaitTitle $p "$dir\note.txt - Papyre") "$dir\note.txt - Papyre"
SaveAs $h 103 "$dir\note.md"
Check 'a name ending in .md stays .md' (WaitTitle $p "$dir\note.md - Papyre") "$dir\note.md - Papyre"
SaveAs $h 103 "$dir\code.rs"
Check 'and so does source code' (WaitTitle $p "$dir\code.rs - Papyre") "$dir\code.rs - Papyre"
SaveAs $h 103 "$dir\code2.rs"
Check 'also when saved again' (WaitTitle $p "$dir\code2.rs - Papyre") "$dir\code2.rs - Papyre"
SaveAs $h 103 "$dir\code3"
Check 'without an extension, it keeps the one it had' (WaitTitle $p "$dir\code3.rs - Papyre") "$dir\code3.rs - Papyre"
Close $p
Remove-Item $dir -Recurse

# Syntax highlighting
$dir = Join-Path $env:SystemDrive 'papyre-colors'
New-Item -ItemType Directory -Force $dir | Out-Null
function OpenAt($name, $text) {
    [IO.File]::WriteAllText("$dir\$name", $text)
    $script:p = Start-Process $exe "`"$dir\$name`"" -PassThru
    Check "$name opens" (WaitTitle $p "$dir\$name - Papyre") "$dir\$name - Papyre"
    $script:h = $p.MainWindowHandle
    $script:edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
}
function StyleAt($at) { Sci 4003 0 -1 | Out-Null; Sci 2010 $at }           # SCI_COLOURISE, SCI_GETSTYLEAT
$text = "# One`n**two** three`n"
OpenAt 'a.txt' $text
Check 'plain text has no lexer' (Sci 4002) 0                               # SCI_GETLEXER
$height = Sci 2279                                                         # SCI_TEXTHEIGHT
SaveAs $h 103 "$dir\b.md"
Check 'it is saved as Markdown' (WaitTitle $p "$dir\b.md - Papyre") "$dir\b.md - Papyre"
Check 'a heading is colored' (StyleAt 2) 6
Check 'and bold text' (StyleAt 8) 2
Check 'lines are as high as before' (Sci 2279) $height
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]403, $zero) | Out-Null          # CMD_HIGHLIGHT
Check 'highlighting turns off' (StyleAt 2) 0
Check 'and that is stored' (Get-ItemProperty $key).Highlighting 0
Close $p
OpenAt 'c.py' "def f(): return 'x'`n"
Check 'it stays off' (StyleAt 0) 0
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]403, $zero) | Out-Null
Check 'until turned on again' (StyleAt 0) 5
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]100, $zero) | Out-Null          # CMD_NEW
Check 'a new file is plain' (Sci 4002) 0
Close $p
Remove-Item $dir -Recurse

# Date and time, with real key presses
Add-Type -Namespace Win -Name Keys -MemberDefinition @'
[DllImport("user32.dll")] public static extern void keybd_event(byte key, byte scan, uint flags, UIntPtr extra);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
'@
function Press([byte[]]$keys) {
    foreach ($k in $keys) { [Win.Keys]::keybd_event($k, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 50 }
    [array]::Reverse($keys)
    foreach ($k in $keys) { [Win.Keys]::keybd_event($k, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 50 }
    Start-Sleep -Milliseconds 300
}
function Typed([byte[]]$keys) {                                            # what the keys add to an empty window
    Sci 2013 | Out-Null; Sci 2180 | Out-Null                               # SCI_SELECTALL, SCI_CLEAR
    Press $keys
    $n = Sci 2006                                                          # SCI_GETLENGTH
    -join $(for ($i = 0; $i -lt $n; $i++) { [char](Sci 2007 $i) })         # SCI_GETCHARAT
}
function Now($format, $got) {                                              # a minute may pass in between
    foreach ($t in (Get-Date), (Get-Date).AddMinutes(-1)) { $s = $t.ToString($format, [cultureinfo]::InvariantCulture); if ($got -ceq $s) { break } }
    $s
}
$p = Start-Process $exe -PassThru
WaitTitle $p 'Untitled - Papyre' | Out-Null
$h = $p.MainWindowHandle
$edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
if ([Win.Keys]::GetForegroundWindow() -ne $h) {
    Press 0x12                                                             # Alt lets this script change the window in front
    [Win.Keys]::SetForegroundWindow($h) | Out-Null
}
Start-Sleep -Milliseconds 500
Check 'Papyre is in front' ([Win.Keys]::GetForegroundWindow()) $h
$got = Typed 0x74; Check 'F5 inserts the date and time' $got (Now 'yyyy-MM-dd HH:mm' $got)
$got = Typed 0x10, 0x74; Check 'Shift+F5 inserts the date' $got (Now 'yyyy-MM-dd' $got)
$got = Typed 0x12, 0x10, 0x74; Check 'Alt+Shift+F5 inserts the time' $got (Now 'HH:mm' $got)
$got = Typed 0x41; Check 'and the menu does not open after it' $got 'a'
Sci 2013 | Out-Null
Press 0x10, 0x74
Check 'the date replaces what was selected' (Sci 2006) 10
Press 0x11, 0x5A
Check 'and one undo takes it back' (Sci 2006) 1
Sci 2013 | Out-Null; Sci 2180 | Out-Null
foreach ($c in 207, 208, 209) { [Win.Api]::SendMessageW($h, 0x111, [IntPtr]$c, $zero) | Out-Null }
Check 'the menu commands insert them too' (Sci 2006) 31
Press 0x11, 0x5A
Sci 2175 | Out-Null                                                        # SCI_EMPTYUNDOBUFFER
Sci 2014 | Out-Null                                                        # SCI_SETSAVEPOINT, to close without a question
Close $p

# Commenting, with real key presses
$dir = Join-Path $env:SystemDrive 'papyre-comments'
New-Item -ItemType Directory -Force $dir | Out-Null
Add-Type -Namespace Win -Name Layout -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr LoadKeyboardLayoutW(string id, uint flags);
[DllImport("user32.dll")] public static extern IntPtr GetKeyboardLayout(uint thread);
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr pid);
'@
function Front {
    if ([Win.Keys]::GetForegroundWindow() -ne $h) {
        Press 0x12
        [Win.Keys]::SetForegroundWindow($h) | Out-Null
    }
    Start-Sleep -Milliseconds 500
}
function Text { $n = Sci 2006; -join $(for ($i = 0; $i -lt $n; $i++) { [char]((Sci 2007 $i) -band 255) }) }
function Item($id) { [Win.Api]::SendMessageW($h, 0x117, $edits, [IntPtr]1) | Out-Null; [Win.Menu]::GetMenuState($edits, $id, 0) -band 3 }
Add-Type -Namespace Win -Name Menu -MemberDefinition @'
[DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
[DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int at);
[DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint id, uint flags);
'@
$add = 0x12, 0x10, 0x43                                                    # Alt+Shift+C
$take = 0x11, 0x10, 0x12, 0x43                                             # Ctrl+Shift+Alt+C
$said = "She said this`nShe said that`n"
OpenAt 'a.md' $said
Front
Sci 2013 | Out-Null
Press $add
Check 'Alt+Shift+C quotes in Markdown' (Text) "> She said this`n> She said that`n"
Press $add
Check 'pressing again quotes the quote' (Text) "> > She said this`n> > She said that`n"
Check 'the lines stay selected' "$(Sci 2143),$(Sci 2145)" "0,$(Sci 2006)"  # SCI_GETSELECTIONSTART, SCI_GETSELECTIONEND
Press $take; Press $take
Check 'Ctrl+Shift+Alt+C takes the marks off' (Text) $said
Press $take
Check 'and then does nothing' (Text) $said
Sci 2176 | Out-Null                                                        # SCI_UNDO
Check 'one undo takes back one press' (Text) "> She said this`n> She said that`n"
$edits = [Win.Menu]::GetSubMenu([Win.Menu]::GetMenu($h), 1)
Check 'the menu has Comment' (Item 210) 0
Sci 2014 | Out-Null
Close $p

OpenAt 'b.cpp' "  if (x)`r`n`r`n    y();`r`n"
Front
Sci 2160 4 17 | Out-Null                                                   # SCI_SETSEL
Press $add
Check 'C++ lines are commented' (Text) "  // if (x)`r`n`r`n  //   y();`r`n"
[Win.Api]::SendMessageW($h, 0x111, [IntPtr]211, $zero) | Out-Null          # CMD_UNCOMMENT
Check 'and uncommented' (Text) "  if (x)`r`n`r`n    y();`r`n"
Sci 2025 4 | Out-Null
Press $add
Press 0x41
Check 'the caret stays in its place, and no menu opens' (Text) "  // ifa (x)`r`n`r`n    y();`r`n"
Sci 2176 | Out-Null
# Brazilian ABNT2 has nothing on AltGr+Shift+C. US-International has a cent sign there
foreach ($layout in @('00010416', 'ABNT2'), @('00020409', 'US-International')) {
    $want = [Win.Layout]::LoadKeyboardLayoutW($layout[0], 1)
    [Win.Api]::PostMessageW($h, 0x50, $zero, $want) | Out-Null             # WM_INPUTLANGCHANGEREQUEST
    Start-Sleep -Milliseconds 500
    Check "$($layout[1]) is in use" ([Win.Layout]::GetKeyboardLayout([Win.Layout]::GetWindowThreadProcessId($h, $zero))) $want
    Press $take
    Check "$($layout[1]): Ctrl+Shift+Alt+C uncomments and types nothing" (Text) "  if (x)`r`n`r`n    y();`r`n"
    Press $add
    Check "$($layout[1]): Alt+Shift+C comments" (Text) "  // if (x)`r`n`r`n    y();`r`n"
}
[Win.Keys]::keybd_event(0x10, 0x2A, 0, [UIntPtr]::Zero)
[Win.Keys]::keybd_event(0xA5, 0x38, 1, [UIntPtr]::Zero)
[Win.Keys]::keybd_event(0x43, 0x2E, 0, [UIntPtr]::Zero)
Start-Sleep -Milliseconds 100
[Win.Keys]::keybd_event(0x43, 0x2E, 2, [UIntPtr]::Zero)
[Win.Keys]::keybd_event(0xA5, 0x38, 3, [UIntPtr]::Zero)
[Win.Keys]::keybd_event(0x10, 0x2A, 2, [UIntPtr]::Zero)
Start-Sleep -Milliseconds 300
Check 'US-International: AltGr+Shift+C still types a cent sign' (Text) "  // if$([char]0xC2)$([char]0xA2) (x)`r`n`r`n    y();`r`n"
Sci 2014 | Out-Null
Close $p

OpenAt 'c.txt' $said
Front
Press $add
Check 'plain text is left alone' (Text) $said
$edits = [Win.Menu]::GetSubMenu([Win.Menu]::GetMenu($h), 1)
Check 'and Comment is greyed out' (Item 210) 1
Close $p
Remove-Item $dir -Recurse

# Font
$p = Open
$h = $p.MainWindowHandle
$edit = [Win.Api]::FindWindowExW($h, $zero, 'Scintilla', $null)
Check 'the font starts at 11 points' (Sci 2062 32) 1100      # SCI_STYLEGETSIZEFRACTIONAL
[Win.Api]::PostMessageW($h, 0x111, [IntPtr]$CMD_FONT, $zero) | Out-Null
$box = $zero
foreach ($i in 1..50) { Start-Sleep -Milliseconds 100; $box = [Win.Api]::FindWindowExW($zero, $zero, '#32770', 'Font'); if ($box -ne $zero) { break } }
if ($box -eq $zero) { throw 'FAILED: no font dialog' }
Start-Sleep -Milliseconds 500
$fonts = [Win.Api]::GetDlgItem($box, 0x470); $size = [Win.Api]::GetDlgItem($box, 0x472)
Check 'the dialog has fonts' ([Win.Api]::IsWindowVisible($fonts)) $true
Check 'and sizes' ([Win.Api]::IsWindowVisible($size)) $true
Check 'but no styles' ([Win.Api]::IsWindowVisible([Win.Api]::GetDlgItem($box, 0x471))) $false
[Win.Api]::SendTextW($fonts, 0x14D, [IntPtr]-1, 'Courier New') | Out-Null                 # CB_SELECTSTRING
[Win.Api]::SendMessageW($box, 0x111, [IntPtr]0x10470, $fonts) | Out-Null                  # CBN_SELCHANGE
[Win.Api]::SendTextW($size, 0x0C, $zero, '16') | Out-Null                                 # WM_SETTEXT
[Win.Api]::SendMessageW($box, 0x111, [IntPtr]0x50472, $size) | Out-Null                   # CBN_EDITCHANGE
[Win.Api]::SendMessageW($box, 0x111, [IntPtr]1, $zero) | Out-Null                         # OK
Start-Sleep -Milliseconds 500
Check 'the chosen font is stored' (Get-ItemProperty $key).Font 'Courier New'
Check 'the size is used at once' (Sci 2062 32) 1600
Close $p
$p = Open
$edit = [Win.Api]::FindWindowExW($p.MainWindowHandle, $zero, 'Scintilla', $null)
Check 'and after reopening' (Sci 2062 32) 1600
Close $p

# The icon of files opened with Papyre
$classes = 'HKCU:\Software\Classes'
$app = "$classes\Applications\Papyre.exe"; $own = "$classes\papyretest_auto_file"; $other = "$classes\papyretest2_auto_file"
function IconOf($k) { if (Test-Path "$k\DefaultIcon") { (Get-Item "$k\DefaultIcon").GetValue('') } }
function SetKey($k, $v) { New-Item $k -Force | Out-Null; Set-Item $k $v }
if (Test-Path $app) { Remove-Item $app -Recurse }
Close (Open)
Check 'nothing is registered before an Open with' (Test-Path $app) $false
foreach ($k in $app, $own) { SetKey "$k\shell\open\command" "`"$exe`" `"%1`"" }
SetKey "$other\shell\open\command" 'notepad.exe "%1"'
SetKey "$other\DefaultIcon" 'notepad.exe,0'
Close (Open)
Check 'files opened with Papyre get the page icon' (IconOf $app) "$exe,-2"
Check 'also kinds that had no program' (IconOf $own) "$exe,-2"
Check 'the command stays' (Get-Item "$own\shell\open\command").GetValue('') "`"$exe`" `"%1`""
Check 'other programs keep their icon' (IconOf $other) 'notepad.exe,0'
SetKey "$own\shell\open\command" 'notepad.exe "%1"'
SetKey "$app\DefaultIcon" 'C:\gone\Papyre.exe,-2'
Close (Open)
Check 'the page goes when another program takes over' (IconOf $own) $null
Check 'and follows Papyre to a new folder' (IconOf $app) "$exe,-2"
foreach ($k in $app, $own, $other) { Remove-Item $k -Recurse }

Remove-Item $key -Recurse
Remove-Item $file
Write-Host 'All tests passed'
