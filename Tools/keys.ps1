# Test klawiatury w prawdziwym oknie: uruchamia prototyp, trzyma W, skręca, wciska R i czyta stan z dziennika.
param([string]$Exe = 'C:\UE5\DriftApex\Build\Gra\Windows\DriftApex.exe')
Add-Type @"
using System; using System.Runtime.InteropServices;
public class K { [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p); [DllImport("user32.dll")] public static extern void keybd_event(byte k, byte s, uint f, UIntPtr e); [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c, uint t); }
"@
$log = 'C:\UE5\DriftApex\Saved\Logs\klawisze.log'; Remove-Item $log -ErrorAction SilentlyContinue
$p = Start-Process $Exe -ArgumentList '-ResX=1920', '-ResY=1200', '-windowed', '-ForceRes', '-DriftSay=klawisze', '-DriftLog', "-abslog=$log" -PassThru
$down = @{}
function Test-Front { $q = [uint32]0; [void][K]::GetWindowThreadProcessId([K]::GetForegroundWindow(), [ref]$q); if ($q -eq $script:p.Id) { return $true }; $o = Get-Process -Id $q -ErrorAction SilentlyContinue; return ($o -and $o.Path -like 'C:\UE5\DriftApex\*') }
function Set-Key([byte]$k, [bool]$on) { if ($on -and -not (Test-Front)) { "okno gry nie jest na wierzchu, pomijam klawisz $k"; return }; [K]::keybd_event($k, [byte][K]::MapVirtualKey($k, 0), $(if ($on) { 0 } else { 2 }), [UIntPtr]::Zero) }
Add-Type -AssemblyName System.Drawing
function Save-View([string]$n) { if (-not (Test-Front)) { "okno gry nie jest na wierzchu, pomijam zdjęcie $n"; return }; $b = New-Object Drawing.Bitmap 1920, 1200; $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $b.Save("C:\UE5\DriftApex\Saved\Bench\okno_$n.png"); $g.Dispose(); $b.Dispose() }
function Wait-Log([string]$t) { for ($i = 0; $i -lt 60 -and -not ((Test-Path $log) -and (Select-String -Path $log -Pattern $t -Quiet)); $i++) { Start-Sleep -Milliseconds 250 } }
Wait-Log 'Trasa akiyama'; Start-Sleep -Milliseconds 700; Save-View '00'
Wait-Log 'Start po'; Start-Sleep -Milliseconds 1100; "okno na wierzchu: $(Test-Front)"; Save-View '01'; Wait-Log 'Odliczanie: start'
Set-Key 0x57 $true; Start-Sleep 5; Set-Key 0x41 $true; Set-Key 0x20 $true; Start-Sleep -Milliseconds 600; Set-Key 0x20 $false; Start-Sleep -Milliseconds 350; Save-View '02'; Set-Key 0x41 $false; Set-Key 0x57 $false
Set-Key 0x53 $true; Start-Sleep 2; Save-View '03'; Set-Key 0x53 $false
Set-Key 0x52 $true; Start-Sleep -Milliseconds 120; Set-Key 0x52 $false; Start-Sleep -Milliseconds 1300; Save-View '04'; Start-Sleep -Milliseconds 1300
# zamykam tylko proces uruchomiony wyżej i jego potomka (mały program startowy otwiera właściwą grę)
$all = Get-CimInstance Win32_Process -Property ProcessId, ParentProcessId; $mine = @($p.Id) + @($all | Where-Object ParentProcessId -eq $p.Id | ForEach-Object ProcessId); foreach ($q in $mine) { Stop-Process -Id $q -Confirm:$false -ErrorAction SilentlyContinue }
Select-String -Path $log -Pattern 'STAN|Start po|Odliczanie|Error' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[ *\d+\]', '' } | Select-Object -First 40
