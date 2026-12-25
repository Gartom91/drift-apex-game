# Windows trzyma programy bez okna na wolnych rdzeniach, przez co import trwa kilka razy dłużej. Skrypt włącza szybkie rdzenie dla importu i pakowania tego projektu i obniża jego priorytet, żeby komputer dalej reagował.
param([int]$Ile = 1)
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Qos { [StructLayout(LayoutKind.Sequential)] struct S { public uint V, C, M; } [DllImport("kernel32.dll", SetLastError=true)] static extern bool SetProcessInformation(IntPtr h, int c, ref S s, int n); public static bool High(IntPtr h) { S s; s.V=1; s.C=1; s.M=0; return SetProcessInformation(h, 4, ref s, 12); } }
'@
$done = @{}; for ($i = 0; $i -lt $Ile; $i++) { foreach ($q in Get-CimInstance Win32_Process -Filter "Name='UnrealEditor-Cmd.exe'") { if ($done[$q.ProcessId] -or $q.CommandLine -notmatch 'DriftApex.*-run=(DriftImport|Cook)') { continue }; $done[$q.ProcessId] = 1; $p = Get-Process -Id $q.ProcessId -ErrorAction SilentlyContinue; if ($p) { $p.PriorityClass = 'BelowNormal'; [void][Qos]::High($p.Handle) } }; if ($Ile -gt 1) { Start-Sleep 10 } }
