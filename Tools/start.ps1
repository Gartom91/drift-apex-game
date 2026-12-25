# Uruchamia gre jak uzytkownik (bez parametrow testowych) i zapisuje zdjecia samego okna gry od pierwszej chwili: start.ps1 [-Sek 20] [-Co 400] [-Args "..."]. Wynik: Saved\Bench\start_NN.jpg i czasy.
param([double]$Sek = 20, [int]$Co = 400, [string]$P = "", [string]$Out = "start")
Add-Type -AssemblyName System.Drawing
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f); [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r); [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT p); [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); public struct R { public int L, T, Ri, B; } public struct PT { public int X, Y; }'
[void][W.U]::SetProcessDPIAware(); $dir = 'C:\UE5\DriftApex\Saved\Bench'; Get-ChildItem $dir -Filter ($Out + '_*.jpg') | Remove-Item
$exe = 'C:\UE5\DriftApex\Build\Gra\Windows\DriftApex.exe'; $t = [Diagnostics.Stopwatch]::StartNew(); $s = if ($P) { Start-Process $exe -ArgumentList $P -PassThru } else { Start-Process $exe -PassThru }
$codec = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }; $q = New-Object Drawing.Imaging.EncoderParameters 1; $q.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 90L
$g = $null; $n = 0; $first = -1
while ($t.Elapsed.TotalSeconds -lt 60) {
  if (-not $g) { $g = Get-Process DriftApex* -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 -and $_.StartTime -ge $s.StartTime.AddSeconds(-1) } | Select-Object -First 1; if (-not $g) { Start-Sleep -Milliseconds 100; continue }; $first = $t.Elapsed.TotalSeconds; "okno po {0:F1} s: {1} ({2})" -f $first, $g.ProcessName, $g.Id }
  if ($t.Elapsed.TotalSeconds - $first -gt $Sek) { break }
  $g.Refresh(); if ($g.HasExited) { "gra zamknela sie sama"; break }
  $k = $t.Elapsed.TotalMilliseconds; $r = New-Object W.U+R; $o = New-Object W.U+PT; [void][W.U]::GetClientRect($g.MainWindowHandle, [ref]$r); [void][W.U]::ClientToScreen($g.MainWindowHandle, [ref]$o)
  if ($r.Ri -gt 100) {  $b = New-Object Drawing.Bitmap $r.Ri, $r.B; $c = [Drawing.Graphics]::FromImage($b); <# tylko okno gry, nigdy cały ekran: obok mogą być prywatne okna #> $dc = $c.GetHdc(); [void][W.U]::PrintWindow($g.MainWindowHandle, $dc, 3); $c.ReleaseHdc($dc); $b.Save(("{0}\{1}_{2:D2}.jpg" -f $dir, $Out, $n), $codec, $q); $c.Dispose(); $b.Dispose(); "{0:D2}: {1:F1} s, {2}x{3}" -f $n, ($k / 1000 - $first), $r.Ri, $r.B; $n++ } else { "{0:F1} s: okno gry jeszcze nie ma rozmiaru" -f ($k / 1000 - $first) }
  Start-Sleep -Milliseconds ([math]::Max(1, $Co - ($t.Elapsed.TotalMilliseconds - $k)))
}
if ($g -and -not $g.HasExited) { [void]$g.CloseMainWindow(); if (-not $g.WaitForExit(8000)) { Stop-Process -Id $g.Id -Confirm:$false; 'zamknieta sila' } }
