# Gra bez okna trafia w Windows na wolne rdzenie; u gracza (okno z przodu) działa na szybkich. Skrypt włącza je dla próby: szybka-gra.ps1 -Nazwa Zimna*
param([string]$Nazwa = 'DriftApex', [int]$Czekaj = 20)
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Qos { [StructLayout(LayoutKind.Sequential)] struct S { public uint V, C, M; } [DllImport("kernel32.dll", SetLastError=true)] static extern bool SetProcessInformation(IntPtr h, int c, ref S s, int n); public static bool High(IntPtr h) { S s; s.V=1; s.C=1; s.M=0; return SetProcessInformation(h, 4, ref s, 12); } }
'@
for ($i = 0; $i -lt $Czekaj; $i++) { $p = @(Get-Process -Name $Nazwa -ErrorAction SilentlyContinue | Where-Object { $_.Path -like '*\DriftApex\Build\*' }); if ($p) { $p | ForEach-Object { "szybkie rdzenie: $([Qos]::High($_.Handle))" }; if ($i -gt 3) { break } }; Start-Sleep 1 }
