# Arkusz porównawczy zrzutów: sheet.ps1 <nazwa> [-Crop x,y,w,h] [-Cols 3] [-W 640]
param([string]$Name, [int[]]$Crop = @(0, 0, 1920, 1200), [int]$Cols = 3, [int]$W = 640, [string]$Out = "$Name-arkusz")
Add-Type -AssemblyName System.Drawing
$dir = 'C:\UE5\DriftApex\Saved\Bench'
$f = @(Get-ChildItem $dir -Filter "$($Name)_*.png" | Where-Object { $_.BaseName -match '_\d\d$' } | Sort-Object Name)
$h = [int]($W * $Crop[3] / $Crop[2]); $rows = [math]::Ceiling($f.Count / $Cols)
$b = New-Object Drawing.Bitmap ($W * $Cols), ($h * $rows)
$g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'
$font = New-Object Drawing.Font 'Arial', 18
for ($i = 0; $i -lt $f.Count; $i++) {
  $im = [Drawing.Image]::FromFile($f[$i].FullName); $x = ($i % $Cols) * $W; $y = [math]::Floor($i / $Cols) * $h
  $to = New-Object Drawing.Rectangle $x, $y, $W, $h; $from = New-Object Drawing.Rectangle $Crop[0], $Crop[1], $Crop[2], $Crop[3]
  $g.DrawImage($im, $to, $from, 'Pixel'); $g.FillRectangle([Drawing.Brushes]::Black, $x, $y, 34, 28)
  $g.DrawString("$i", $font, [Drawing.Brushes]::Yellow, $x, $y); $im.Dispose()
}
$g.Dispose(); $p = Join-Path $dir "$Out.jpg"; $b.Save($p, [Drawing.Imaging.ImageFormat]::Jpeg); $b.Dispose(); $p
