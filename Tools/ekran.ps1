# Zdjęcia prawdziwego ekranu (także klatek dorobionych przez kartę): ekran.ps1 <nazwa> <ile> [co ile ms]
param([string]$Name, [int]$Count = 12, [int]$Every = 0)
Add-Type -AssemblyName System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class Dpi { [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
[void][Dpi]::SetProcessDPIAware(); $L = @(); $W = [Diagnostics.Stopwatch]::StartNew()
for ($i = 0; $i -lt $Count; $i++) { $B = New-Object Drawing.Bitmap 1920, 1200; $G = [Drawing.Graphics]::FromImage($B); $G.CopyFromScreen(0, 0, 0, 0, $B.Size); $G.Dispose(); $L += $B; if ($Every) { Start-Sleep -Milliseconds $Every } }
"$Count w $($W.ElapsedMilliseconds) ms"; $i = 0; foreach ($B in $L) { $B.Save(("C:\UE5\DriftApex\Saved\Bench\rec\{0}_{1:000}.png" -f $Name, $i++)); $B.Dispose() }
