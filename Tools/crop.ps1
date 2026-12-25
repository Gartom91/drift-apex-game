# Zbliżenia z jednego zdjęcia obok siebie: crop.ps1 <nazwa bez .png> -R "x,y,w,h;x,y,w,h" [-Z 2]
param([string]$Name, [string]$R, [double]$Z = 2, [string]$Out = "$Name-zblizenie")
Add-Type -AssemblyName System.Drawing; $d = 'C:\UE5\DriftApex\Saved\Bench'; $b = [Drawing.Bitmap]::FromFile("$d\$Name.png"); $L = @($R -split ';' | ForEach-Object { , [int[]]($_ -split ',') }); $w = 0; $h = 0; foreach ($q in $L) { $w += [int]($q[2] * $Z) + 6; $h = [math]::Max($h, [int]($q[3] * $Z)) }
$o = New-Object Drawing.Bitmap $w, $h; $g = [Drawing.Graphics]::FromImage($o); $g.InterpolationMode = 'HighQualityBicubic'; $x = 0; foreach ($q in $L) { $g.DrawImage($b, (New-Object Drawing.Rectangle $x, 0, ([int]($q[2] * $Z)), ([int]($q[3] * $Z))), (New-Object Drawing.Rectangle $q[0], $q[1], $q[2], $q[3]), 'Pixel'); $x += [int]($q[2] * $Z) + 6 }
$g.Dispose(); $o.Save("$d\$Out.jpg", [Drawing.Imaging.ImageFormat]::Jpeg); "$d\$Out.jpg"
