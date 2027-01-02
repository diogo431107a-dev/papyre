$ErrorActionPreference='Stop'; $exe="$(Split-Path $PSScriptRoot)\build\Papyre.exe"; $ProgressPreference='SilentlyContinue'
Add-Type -AssemblyName System.Drawing
Add-Type -Namespace W -Name P -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();[DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint f);[DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int t,bool r);'
$n=0
foreach($f in 'notes.md','scroll.py','fire.cpp','app.js'){ $n++; $p=Start-Process $exe "`"$PSScriptRoot\show\$f`"" -PassThru; Start-Sleep 2; $p.Refresh(); $h=$p.MainWindowHandle
[W.P]::MoveWindow($h,0,0,660,620,$true)|Out-Null; Start-Sleep 1; $b=New-Object Drawing.Bitmap 660,620; $g=[Drawing.Graphics]::FromImage($b); $dc=$g.GetHdc(); [W.P]::PrintWindow($h,$dc,2)|Out-Null; $g.ReleaseHdc($dc)
$s=New-Object IO.MemoryStream; $b.Save($s,[Drawing.Imaging.ImageFormat]::Png); "PNG$n "+[Convert]::ToBase64String($s.ToArray()); $p.Kill()}
