# Pomiary bez okna ustępują graczowi: gdy ruszy gra z oknem, zamyka tylko gry uruchomione bez okna i zostawia plik Intermediate\stop.txt
param([int]$Sekund = 1200)
$stop = Join-Path $PSScriptRoot '..\Intermediate\stop.txt'; Remove-Item $stop -ErrorAction SilentlyContinue; $end = (Get-Date).AddSeconds($Sekund)
while ((Get-Date) -lt $end) { $all = @(Get-CimInstance Win32_Process -Filter "Name='DriftApex.exe'"); $mine = @($all | Where-Object { $_.CommandLine -match '-RenderOffScreen' }); $his = @($all | Where-Object { $_.CommandLine -and $_.CommandLine -notmatch '-RenderOffScreen' }); if ($his.Count) { Set-Content $stop 'gracz'; foreach ($p in $mine) { Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue }; exit }; Start-Sleep 2 }
