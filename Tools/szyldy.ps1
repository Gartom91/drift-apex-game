# Atlas podświetlanych szyldów do budynków w Neonie: Intermediate/Export/tex/szyldy-stare.png (kolor sRGB, 2048 x 2048). Uruchomienie: powershell -NoProfile -ExecutionPolicy Bypass -File Tools/szyldy.ps1
# Górna część: 12 rzędów po 2 szyldy poziome 1024 x 128 (kasetony nad witryną). Dolna: 16 szyldów pionowych 128 x 512 (kolumny szyldów na rogu budynku).
Add-Type -AssemblyName System.Drawing
$N = 2048; $b = New-Object Drawing.Bitmap $N, $N; $g = [Drawing.Graphics]::FromImage($b); $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.InterpolationMode = 'HighQualityBicubic'; $g.Clear([Drawing.Color]::White)
function C($h) { [Drawing.ColorTranslator]::FromHtml($h) }
function J($h) { -join ($h -split ' ' | ForEach-Object { [char][Convert]::ToInt32($_, 16) }) }
function Tekst($t, $font, $style, $size, $col, $x, $y, $w, $h) { # kształt liter mierzony dokładnie i ustawiony na środku pola, więc nic się nie obcina
  $p = New-Object Drawing.Drawing2D.GraphicsPath; $p.FillMode = 'Winding'; $p.AddString($t, (New-Object Drawing.FontFamily $font), [int][Drawing.FontStyle]$style, [single]$size, (New-Object Drawing.PointF 0, 0), [Drawing.StringFormat]::GenericTypographic); $r = $p.GetBounds(); if ($r.Width -lt 1) { return }
  $k = [double][Math]::Min([double]1, [double][Math]::Min([double]($w / $r.Width), [double]($h / $r.Height))); $m = New-Object Drawing.Drawing2D.Matrix; $m.Translate([single]($x + $w / 2), [single]($y + $h / 2)); $m.Scale([single]$k, [single]$k); $m.Translate([single](-$r.X - $r.Width / 2), [single](-$r.Y - $r.Height / 2)); $p.Transform($m); $g.FillPath((New-Object Drawing.SolidBrush (C $col)), $p)
}
function Pole($x, $y, $w, $h, $col) { $B2 = New-Object Drawing.SolidBrush (C $col); $g.FillRectangle($B2, [single]$x, [single]$y, [single]$w, [single]$h) }
function Kolo($x, $y, $r, $col) { $B2 = New-Object Drawing.SolidBrush (C $col); $g.FillEllipse($B2, [single]($x - $r), [single]($y - $r), [single](2 * $r), [single](2 * $r)) }
$jp = 'Yu Gothic'; $mi = 'MS Gothic'; $en = 'Segoe UI Black'; $e2 = 'Bahnschrift'
# napisy japońskie jako kody znaków, żeby plik nie zależał od kodowania: tło, kolor napisu, duży napis, mały napis, ozdoba
$H = @(
 @('#b3171b', '#fff3da', '30E9 30FC 30E1 30F3', '9EBA 51E6 0020 3000 6DF1 591C 55B6 696D', 'miska'),   # ラーメン 麺処 深夜営業
 @('#f4f1e6', '#0b7a3c', '5C0F 5C71 85AC 5C40', '51E6 65B9 305B 3093 53D7 4ED8', 'krzyz'),              # 小山薬局 処方せん受付
 @('#1a2f6b', '#ffffff', '30B3 30A4 30F3 30E9 30F3 30C9 30EA 30FC', '5E74 4E2D 7121 4F11', 'pralka'),  # コインランドリー 年中無休
 @('#14100e', '#ffcf6a', '5C45 9152 5C4B 3000 6E2F', '713C 9CE5 3000 5730 9152', 'lampion'),           # 居酒屋 港 焼鳥 地酒
 @('#ffd400', '#c4161c', '7121 6599 6848 5185 6240', '0032 0034 0048', 'strzalka'),                     # 無料案内所 24H
 @('#e8e4da', '#22303a', '7F8E 5BB9 5BA4 3000 6F6E', '30AB 30C3 30C8 3000 30D1 30FC 30DE', 'pas'),      # 美容室 潮
 @('#0e5e63', '#f7f2dc', '9B5A 6E05 6C34 7523', '9BAE 9B5A 3000 76F4 9001', 'ryba'),                    # 魚清水産 鮮魚 直送
 @('#5a1370', '#ffe04d', '30AB 30E9 30AA 30B1', '671D 307E 3067 55B6 696D', 'nuta'),                    # カラオケ 朝まで営業
 @('#f6f6f2', '#1b57a6', '6E2F 4E0D 52D5 7523', '8CC3 8CB8 3000 58F2 8CB7', 'dom'),                     # 港不動産 賃貸 売買
 @('#d9480f', '#ffffff', '5F01 5F53 3000 304A 306B 304E 308A', '624B 4F5C 308A', 'pas'),                # 弁当 おにぎり
 @('#101418', '#9fe8ff', '30B2 30FC 30E0 30BB 30F3 30BF 30FC', '0055 0046 004F 3000 0043 0041 0054 0043 0048 0045 0052', 'gwiazda'), # ゲームセンター
 @('#23402c', '#f3ead2', '55AB 8336 3000 706F 53F0', '73C8 7432 3000 8EFD 98DF', 'filizanka'),          # 喫茶 灯台 珈琲 軽食
 @('#f2efe6', '#a01818', '4E2D 83EF 6599 7406 3000 9F8D 9580', '9903 5B50 3000 7092 98EF', 'pas'),      # 中華料理 龍門
 @('#26262b', '#f5f5f5', '53E4 7740 3000 6CE2 6B62 5834', '8CB7 53D6 4E2D', 'pas'),                     # 古着 波止場 買取中
 @('#0a4aa0', '#ffe600', '99D0 8ECA 5834 3000 7A7A 0020 3042 308A', '0033 0030 5206 3000 0032 0030 0030 5186', 'P'), # 駐車場
 @('#7a0f2b', '#ffd9e3', '30B9 30CA 30C3 30AF 3000 3072 3068 307F', '4F1A 54E1 5236', 'pas'),           # スナック ひとみ
 @('#efe9da', '#3a2415', '624B 6253 3061 0020 305D 3070 3000 5DDD 53E3', '5929 3077 3089', 'miska'),    # 手打ちそば 川口
 @('#113a2c', '#c9ffd9', '9EBB 96C0 3000 767D 9F8D', '7981 7159 0020 5353 3042 308A', 'pas')            # 麻雀 白龍
)
$E = @(@('#0f1012', '#ff6a1f', 'GARAGE 86', 'TUNE / REPAIR / TYRE', 'kolo'), @('#e9e9e4', '#b01216', 'KAZE MOTOR PARTS', 'USED PARTS & WHEELS', 'kolo'), @('#1c1c20', '#e8f5ff', 'HARBOR RECORDS', 'VINYL / CD / TAPE', 'plyta'), @('#ffffff', '#0d7f5f', 'DAILY MART 24', 'FOOD & DRINK', 'pasy'), @('#0b1f4a', '#ffffff', 'BLUE WHALE BAR', '2F / OPEN 18:00', 'pas'), @('#f3c21b', '#17130a', 'SPEED CURRY', 'TAKE OUT OK', 'pas'))
function Znak($k, $x, $y, $r, $col, $bg) {
  $P = New-Object Drawing.Pen (C $col), ([single]($r * .16)); $B2 = New-Object Drawing.SolidBrush (C $col)
  switch ($k) {
    'krzyz' { Pole ($x - $r) ($y - $r * .34) ($r * 2) ($r * .68) $col; Pole ($x - $r * .34) ($y - $r) ($r * .68) ($r * 2) $col }
    'miska' { $g.FillPie($B2, [single]($x - $r), [single]($y - $r * .9), [single]($r * 2), [single]($r * 1.8), 0, 180); Pole ($x - $r * .4) ($y + $r * .8) ($r * .8) ($r * .16) $col; foreach ($i in -1, 0, 1) { $g.DrawBezier($P, [single]($x + $i * $r * .5), [single]($y - $r * .2), [single]($x + $i * $r * .5 + $r * .25), [single]($y - $r * .45), [single]($x + $i * $r * .5 - $r * .25), [single]($y - $r * .7), [single]($x + $i * $r * .5), [single]($y - $r * .95)) } }
    'pralka' { $g.DrawRectangle($P, [single]($x - $r * .85), [single]($y - $r), [single]($r * 1.7), [single]($r * 2)); $g.DrawEllipse($P, [single]($x - $r * .5), [single]($y - $r * .3), [single]$r, [single]$r); Pole ($x - $r * .6) ($y - $r * .75) ($r * .5) ($r * .14) $col }
    'lampion' { Kolo $x $y ($r * .82) '#d8301c'; Pole ($x - $r * .4) ($y - $r) ($r * .8) ($r * .16) '#120c08'; Pole ($x - $r * .4) ($y + $r * .84) ($r * .8) ($r * .16) '#120c08'; foreach ($i in -2, -1, 0, 1, 2) { Pole ($x - $r * .74) ($y + $i * $r * .28) ($r * 1.48) 2 '#7a1208' }; Tekst (J '9152') $jp 'Bold' ($r * 1.0) '#fff0c8' ($x - $r) ($y - $r) ($r * 2) ($r * 2.05) }
    'strzalka' { $pts = @((New-Object Drawing.PointF ($x - $r), ($y - $r * .3)), (New-Object Drawing.PointF $x, ($y - $r * .3)), (New-Object Drawing.PointF $x, ($y - $r * .8)), (New-Object Drawing.PointF ($x + $r), $y), (New-Object Drawing.PointF $x, ($y + $r * .8)), (New-Object Drawing.PointF $x, ($y + $r * .3)), (New-Object Drawing.PointF ($x - $r), ($y + $r * .3))); $g.FillPolygon($B2, [Drawing.PointF[]]$pts) }
    'ryba' { $g.FillEllipse($B2, [single]($x - $r), [single]($y - $r * .45), [single]($r * 1.5), [single]($r * .9)); $pts = @((New-Object Drawing.PointF ($x + $r * .3), $y), (New-Object Drawing.PointF ($x + $r), ($y - $r * .5)), (New-Object Drawing.PointF ($x + $r), ($y + $r * .5))); $g.FillPolygon($B2, [Drawing.PointF[]]$pts); Kolo ($x - $r * .6) ($y - $r * .1) ($r * .09) $bg }
    'nuta' { Kolo ($x - $r * .45) ($y + $r * .6) ($r * .32) $col; Kolo ($x + $r * .55) ($y + $r * .4) ($r * .32) $col; Pole ($x - $r * .27) ($y - $r * .8) ($r * .16) ($r * 1.4) $col; Pole ($x + $r * .72) ($y - $r) ($r * .16) ($r * 1.4) $col; Pole ($x - $r * .27) ($y - $r) ($r * 1.15) ($r * .34) $col }
    'dom' { $pts = @((New-Object Drawing.PointF ($x - $r), $y), (New-Object Drawing.PointF $x, ($y - $r)), (New-Object Drawing.PointF ($x + $r), $y)); $g.FillPolygon($B2, [Drawing.PointF[]]$pts); Pole ($x - $r * .7) $y ($r * 1.4) ($r * .85) $col; Pole ($x - $r * .2) ($y + $r * .3) ($r * .4) ($r * .55) $bg }
    'gwiazda' { $pts = @(); for ($i = 0; $i -lt 10; $i++) { $q = $r * $(if ($i % 2) { .42 } else { 1 }); $a = [Math]::PI * ($i / 5 - .5); $pts += New-Object Drawing.PointF ([single]($x + $q * [Math]::Cos($a))), ([single]($y + $q * [Math]::Sin($a))) }; $g.FillPolygon($B2, [Drawing.PointF[]]$pts) }
    'filizanka' { $g.FillPie($B2, [single]($x - $r), [single]($y - $r * .9), [single]($r * 1.6), [single]($r * 1.6), 0, 180); $g.DrawEllipse($P, [single]($x + $r * .4), [single]($y - $r * .1), [single]($r * .55), [single]($r * .5)); Pole ($x - $r) ($y + $r * .82) ($r * 1.7) ($r * .14) $col }
    'P' { Pole ($x - $r) ($y - $r) ($r * 2) ($r * 2) $col; Tekst 'P' $en 'Regular' ($r * 2) $bg ($x - $r) ($y - $r) ($r * 2) ($r * 1.95) }
    'kolo' { Kolo $x $y $r $col; Kolo $x $y ($r * .74) $bg; for ($i = 0; $i -lt 5; $i++) { $a = $i * 1.2566; $g.DrawLine($P, [single]$x, [single]$y, [single]($x + $r * .8 * [Math]::Cos($a)), [single]($y + $r * .8 * [Math]::Sin($a))) }; Kolo $x $y ($r * .24) $col }
    'plyta' { Kolo $x $y $r $col; Kolo $x $y ($r * .92) '#08080a'; Kolo $x $y ($r * .36) '#d8301c'; Kolo $x $y ($r * .07) $col }
  }
}
for ($i = 0; $i -lt 24; $i++) {
  $q = $(if ($i -lt 18) { $H[$i] } else { $E[$i - 18] }); $x = ($i % 2) * 1024; $y = [Math]::Floor($i / 2) * 128; Pole $x $y 1024 128 $q[0]; $jj = $i -lt 18; $big = $(if ($jj) { J $q[2] } else { $q[2] }); $sm = $(if ($jj) { J $q[3] } else { $q[3] }); $F1 = $(if ($jj) { $jp } else { $en })
  switch ($q[4]) { 'pas' { Pole $x ($y + 108) 1024 9 $q[1]; $tx = 40 } 'pasy' { Pole $x $y 1024 20 '#e8730c'; Pole $x ($y + 20) 1024 10 '#ffffff'; Pole $x ($y + 98) 1024 30 $q[1]; $tx = 40 } default { Znak $q[4] ($x + 88) ($y + 64) 44 $q[1] $q[0]; $tx = 168 } }
  if ($q[4] -eq 'pasy') { Tekst $big $F1 'Bold' 66 $q[1] ($x + 40) ($y + 26) 640 74; Tekst $sm $e2 'Bold' 34 $q[1] ($x + 700) ($y + 28) 290 70 }
  else { Tekst $big $F1 $(if ($jj) { 'Bold' } else { 'Regular' }) $(if ($jj) { 92 } else { 78 }) $q[1] ($x + $tx) ($y + 12) (724 - $tx) $(if ($q[4] -eq 'pas') { 88 } else { 104 }); Tekst $sm $(if ($jj) { $jp } else { $e2 }) 'Bold' 40 $q[1] ($x + 772) ($y + 24) 228 $(if ($q[4] -eq 'pas') { 66 } else { 80 }) }
}
# pionowe: znaki jeden pod drugim
$V = @(@('#c4161c', '#ffffff', '713C 8089'), @('#ffffff', '#1b57a6', '6B6F 79D1'), @('#111318', '#ffd24a', '9152 5834'), @('#0b7a3c', '#ffffff', '85AC'), @('#ffd400', '#111111', '8CEA 5C4B'), @('#f4f1e6', '#b3171b', '9EBB 5A46'), @('#5a1370', '#ffffff', '30AB 30E9 30AA 30B1'), @('#0a4aa0', '#ffffff', '6574 4F53 9662'), @('#101418', '#ff5aa8', '30D0 30FC'), @('#e8e4da', '#22303a', '6CD5 5F8B'), @('#d9480f', '#fff3da', '725B 4E3C'), @('#113a2c', '#ffffff', '56F2 7881'), @('#1a2f6b', '#ffe04d', '5B66 7FD2 587E'), @('#f6f6f2', '#0e5e63', '773C 79D1'), @('#7a0f2b', '#ffe9d0', '5BFF 53F8'), @('#26262b', '#7dffb0', '96C0 8358'))
for ($i = 0; $i -lt 16; $i++) { $q = $V[$i]; $x = $i * 128; $y = 1536; Pole $x $y 128 512 $q[0]; $z = $q[2] -split ' '; $n = $z.Count; $s = [Math]::Min([double]108, [double](408 / $n)); $top = $y + 226 - $s * $n * .53; for ($k = 0; $k -lt $n; $k++) { $ch = $(if ($z[$k] -eq '30FC') { '|' } else { J $z[$k] }); Tekst $ch $jp 'Bold' ($s * .98) $q[1] ($x + 10) ($top + $k * $s * 1.06) 108 ($s * .96) }; Pole $x ($y + 498) 128 14 $q[1]; Tekst ('{0}F' -f (2 + $i % 4)) $e2 'Bold' 34 $q[1] $x ($y + 456) 128 40 }
$g.Dispose(); $b.Save((Join-Path (Get-Location) 'Intermediate/Export/tex/szyldy-stare.png'), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
