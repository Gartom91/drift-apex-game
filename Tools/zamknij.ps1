# Zamyka próby tego projektu, które przekroczyły czas: "timeout" z Git Bash kończy tylko swój proces, a gra bez okna zostaje. Param: nazwa próby (-DriftSay= albo dziennik)
param([Parameter(Mandatory)][string]$Nazwa)
foreach ($q in Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe' OR Name='DriftApex.exe' OR Name='DriftApex-Win64-Shipping.exe'") { if ($q.CommandLine -match "DriftApex" -and $q.CommandLine -match "Logs\\+$([regex]::Escape($Nazwa))\.log") { Stop-Process -Id $q.ProcessId -Force -Confirm:$false -ErrorAction SilentlyContinue; "zamknięto $($q.ProcessId)" } }
