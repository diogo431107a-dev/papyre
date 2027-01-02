$ErrorActionPreference='Stop'
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Diagnostics; using System.Linq; using System.Runtime.InteropServices; using System.Threading;
public static class B {
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr FindWindowExW(IntPtr p,IntPtr a,string c,string t);
 [DllImport("user32.dll")] static extern IntPtr SendMessageW(IntPtr h,uint m,IntPtr w,IntPtr l);
 static double ms(long t){return t*1000.0/Stopwatch.Frequency;}
 static string S(List<double> v){v.Sort();return string.Format("median {0:F3}  p99 {1:F3}  max {2:F3} ms (n={3})",v[v.Count/2],v[(int)(v.Count*0.99)],v[v.Count-1],v.Count);}
 public static Process Open(string exe,string f,out double t){long a=Stopwatch.GetTimestamp();var p=Process.Start(new ProcessStartInfo(exe,"\""+f+"\""){UseShellExecute=false});p.WaitForInputIdle();t=ms(Stopwatch.GetTimestamp()-a);return p;}
 public static void Shut(Process p){for(int i=0;i<100&&p.MainWindowHandle==IntPtr.Zero;i++){Thread.Sleep(20);p.Refresh();}p.Kill();p.WaitForExit();}
 public static double Launch(string exe,string f){double t;var p=Open(exe,f,out t);Shut(p);return t;}
 public static string Sum(double[] v){return S(v.ToList());}
 [DllImport("user32.dll")] static extern bool UpdateWindow(IntPtr h);
 public static string Type2(string exe,string f,int keys,bool end){
  double t;var p=Open(exe,f,out t);for(int i=0;i<200&&p.MainWindowHandle==IntPtr.Zero;i++){Thread.Sleep(20);p.Refresh();}
  IntPtr e=FindWindowExW(p.MainWindowHandle,IntPtr.Zero,"Scintilla",null);Thread.Sleep(400);long a=Stopwatch.GetTimestamp();string r="";
  if(end){SendMessageW(e,2318,IntPtr.Zero,IntPtr.Zero);UpdateWindow(e);r="jump to end "+ms(Stopwatch.GetTimestamp()-a).ToString("F0")+" ms  ";Thread.Sleep(1500);}
  else for(int i=0;i<12;i++)SendMessageW(e,2300,IntPtr.Zero,IntPtr.Zero);
  var v=new List<double>();string text="word, \"and\" ";
  for(int i=0;i<keys;i++){a=Stopwatch.GetTimestamp();SendMessageW(e,0x102,(IntPtr)text[i%text.Length],IntPtr.Zero);UpdateWindow(e);v.Add(ms(Stopwatch.GetTimestamp()-a));Thread.Sleep(8);}
  p.Refresh();r+="key+paint "+S(v)+string.Format(" mem {0:F1} MB",p.PrivateMemorySize64/1048576.0);p.Kill();p.WaitForExit();return r;}
 public static string Typing(string exe,string f,string text){
  double t;var p=Open(exe,f,out t);for(int i=0;i<200&&p.MainWindowHandle==IntPtr.Zero;i++){Thread.Sleep(20);p.Refresh();}
  IntPtr h=p.MainWindowHandle,e=FindWindowExW(h,IntPtr.Zero,"Scintilla",null);Thread.Sleep(500);
  var keys=new List<double>();
  foreach(char c in text){long a=Stopwatch.GetTimestamp();SendMessageW(e,0x102,(IntPtr)c,IntPtr.Zero);keys.Add(ms(Stopwatch.GetTimestamp()-a));Thread.Sleep(15);}
  var ping=new List<double>();
  for(int r=0;r<8;r++){SendMessageW(e,0x102,(IntPtr)'.',IntPtr.Zero);long s=Stopwatch.GetTimestamp();while(ms(Stopwatch.GetTimestamp()-s)<1200){long a=Stopwatch.GetTimestamp();SendMessageW(h,0,IntPtr.Zero,IntPtr.Zero);ping.Add(ms(Stopwatch.GetTimestamp()-a));}}
  p.Refresh();long mem=p.PrivateMemorySize64;int marks=0;for(int i=0;i<3000;i++)marks+=(int)SendMessageW(e,2507,(IntPtr)8,(IntPtr)i);
  p.Kill();p.WaitForExit();
  return "keys: "+S(keys)+"  | busy around 8 checks: "+S(ping)+string.Format("  | memory {0:F1} MB, underlined bytes {1}",mem/1048576.0,marks);}
}
'@

$root=Split-Path $PSScriptRoot; $new="$root\build\Papyre.exe"; $old="$env:TEMP\old\Papyre-0.1.0\Papyre.exe"; $ProgressPreference='SilentlyContinue'
Invoke-WebRequest https://github.com/diogo431107a-dev/papyre/releases/download/v0.1.0/Papyre-0.1.0-windows-x64.zip -OutFile $env:TEMP\old.zip; Expand-Archive $env:TEMP\old.zip $env:TEMP\old -Force
$key='HKCU:\Software\Papyre'; New-Item $key -Force|Out-Null; function On($v){Set-ItemProperty $key Highlighting $v -Type DWord}
$d="$env:TEMP\b"; New-Item -ItemType Directory -Force $d|Out-Null
$cpp=[IO.File]::ReadAllText("$root\scintilla\src\Editor.cxx"); $md=[IO.File]::ReadAllText("$PSScriptRoot\show\notes.md").Replace("---`ntitle: The Papyrus Notes`n---`n",'')
[IO.File]::WriteAllText("$d\a.txt",$cpp); [IO.File]::WriteAllText("$d\a.cpp",$cpp); [IO.File]::WriteAllText("$d\a.md",$md*300)
[IO.File]::WriteAllText("$d\big.cpp",$cpp*40); [IO.File]::WriteAllText("$d\big.md",$md*12000)
Get-ChildItem $d | %{"BENCH file $($_.Name) $($_.Length)"}; "BENCH exe old $((Get-Item $old).Length) new $((Get-Item $new).Length)"
$runs=@(@('0.1.0 txt',$old,'a.txt',1),@('new txt',$new,'a.txt',1),@('new cpp off',$new,'a.cpp',0),@('new cpp on',$new,'a.cpp',1),@('new md off',$new,'a.md',0),@('new md on',$new,'a.md',1))
$l=@{}; foreach($r in $runs){$l[$r[0]]=@(); [B]::Launch($r[1],"$d\$($r[2])")|Out-Null;[B]::Launch($r[1],"$d\$($r[2])")|Out-Null}
foreach($i in 1..30){foreach($r in ($runs|Sort-Object {Get-Random})){On $r[3]; $l[$r[0]]+=[B]::Launch($r[1],"$d\$($r[2])")}}
foreach($r in $runs){"BENCH launch $($r[0]): "+[B]::Sum($l[$r[0]])}
foreach($r in $runs){On $r[3]; "BENCH typing $($r[0]): "+[B]::Type2($r[1],"$d\$($r[2])",300,$false)}
foreach($f in 'big.cpp','big.md'){foreach($v in 0,1){On $v; "BENCH $f on=$v : "+[B]::Type2($new,"$d\$f",60,$true)}}
