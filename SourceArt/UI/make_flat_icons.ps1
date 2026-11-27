# Draws the flat UI glyphs (slot, category and panel icons) as 128 px PNGs with transparency.
# Coordinates are on a 0-100 grid. Run: powershell -File make_flat_icons.ps1
Add-Type -AssemblyName System.Drawing
$Out = Join-Path $PSScriptRoot 'Glyphs'
New-Item -ItemType Directory -Force $Out | Out-Null
$Size = 128
$Ink = [Drawing.Color]::FromArgb(255, 236, 226, 200)

function New-Glyph([string]$Name, [scriptblock]$Draw) {
    $bmp = New-Object Drawing.Bitmap $Size, $Size
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.ScaleTransform($Size / 100, $Size / 100)
    $brush = New-Object Drawing.SolidBrush $Ink
    $cut = New-Object Drawing.SolidBrush ([Drawing.Color]::Transparent)
    & $Draw $g $brush
    $bmp.Save((Join-Path $Out "T_Glyph_$Name.png"), [Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}

function Poly($g, $b, [float[]]$xy) {
    $pts = for ($i = 0; $i -lt $xy.Count; $i += 2) { New-Object Drawing.PointF $xy[$i], $xy[$i + 1] }
    $g.FillPolygon($b, [Drawing.PointF[]]$pts)
}

function RoundRect($g, $b, [float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath
    $p.AddArc($x, $y, 2 * $r, 2 * $r, 180, 90)
    $p.AddArc($x + $w - 2 * $r, $y, 2 * $r, 2 * $r, 270, 90)
    $p.AddArc($x + $w - 2 * $r, $y + $h - 2 * $r, 2 * $r, 2 * $r, 0, 90)
    $p.AddArc($x, $y + $h - 2 * $r, 2 * $r, 2 * $r, 90, 90)
    $p.CloseFigure()
    $g.FillPath($b, $p)
}

# Punches a shape out to transparency so glyphs can have inner detail.
function Clear-Glyph($g, [scriptblock]$Shape) {
    $old = $g.CompositingMode
    $g.CompositingMode = 'SourceCopy'
    & $Shape (New-Object Drawing.SolidBrush ([Drawing.Color]::Transparent))
    $g.CompositingMode = $old
}

$shirt = { param($g, $b) Poly $g $b @(30,14, 40,14, 44,20, 56,20, 60,14, 70,14, 92,30, 84,46, 72,40, 72,88, 28,88, 28,40, 16,46, 8,30) }
New-Glyph 'Torso' $shirt
New-Glyph 'Roupas' $shirt
New-Glyph 'Equipamento' $shirt

New-Glyph 'Pernas' { param($g, $b)
    Poly $g $b @(20,22, 80,22, 88,74, 58,78, 50,46, 42,78, 12,74)
}

New-Glyph 'Cabeca' { param($g, $b)
    $g.FillPie($b, 18, 22, 58, 56, 180, 180)
    RoundRect $g $b 18 46 72 10 5
}

New-Glyph 'Luvas' { param($g, $b)
    RoundRect $g $b 30 44 40 40 10
    foreach ($x in 30, 40.5, 51, 61.5) { RoundRect $g $b $x 18 8.5 34 4 }
    # thumb, tilted out from the palm
    $g.TranslateTransform(32, 62); $g.RotateTransform(-40)
    RoundRect $g $b -5 -28 10 28 5
    $g.ResetTransform(); $g.ScaleTransform($Size / 100, $Size / 100)
    RoundRect $g $b 28 80 44 10 3
}

New-Glyph 'Cinto' { param($g, $b)
    RoundRect $g $b 6 40 88 20 6
    Clear-Glyph $g { param($c) RoundRect $g $c 40 34 22 32 4 }
    $pen = New-Object Drawing.Pen $Ink, 5
    $g.DrawRectangle($pen, 42.5, 36.5, 17, 27)
    $g.FillRectangle($b, 49, 46, 14, 8)
}

New-Glyph 'Pes' { param($g, $b)
    Poly $g $b @(34,10, 60,10, 60,58, 86,66, 90,80, 90,88, 24,88, 24,80, 34,72)
}

New-Glyph 'Mochila' { param($g, $b)
    $pen = New-Object Drawing.Pen $Ink, 7
    $g.DrawArc($pen, 36, 8, 28, 22, 180, 180)
    RoundRect $g $b 18 18 64 72 16
    Clear-Glyph $g { param($c) RoundRect $g $c 30 52 40 26 6 }
    RoundRect $g $b 34 56 32 18 4
    Clear-Glyph $g { param($c) $g.FillRectangle($c, 30, 62, 40, 4) }
}

New-Glyph 'Todos' { param($g, $b)
    foreach ($x in 14, 54) { foreach ($y in 14, 54) { RoundRect $g $b $x $y 32 32 7 } }
}

New-Glyph 'Ferramentas' { param($g, $b)
    $g.TranslateTransform(50, 50); $g.RotateTransform(45)
    RoundRect $g $b -4 -40 8 80 3
    Poly $g $b @(-22,-40, 22,-40, 16,-30, -16,-30)
    $g.RotateTransform(-90)
    RoundRect $g $b -4 -40 8 80 3
    Poly $g $b @(-3,-42, 18,-46, 22,-26, -3,-26)
}

New-Glyph 'Materiais' { param($g, $b)
    Poly $g $b @(12,84, 20,66, 46,66, 52,84)
    Poly $g $b @(50,84, 56,66, 82,66, 90,84)
    Poly $g $b @(30,62, 38,44, 62,44, 70,62)
}

New-Glyph 'Cadeado' { param($g, $b)
    $pen = New-Object Drawing.Pen $Ink, 9
    $g.DrawArc($pen, 30, 10, 40, 44, 180, 180)
    $g.DrawLine($pen, 30, 32, 30, 46)
    $g.DrawLine($pen, 70, 32, 70, 46)
    RoundRect $g $b 20 44 60 46 8
    Clear-Glyph $g { param($c) $g.FillEllipse($c, 45, 56, 10, 10); $g.FillRectangle($c, 48, 62, 4, 14) }
}

New-Glyph 'Check' { param($g, $b)
    $pen = New-Object Drawing.Pen $Ink, 13
    $pen.StartCap = 'Round'; $pen.EndCap = 'Round'; $pen.LineJoin = 'Round'
    $g.DrawLines($pen, [Drawing.PointF[]]@((New-Object Drawing.PointF 18, 52), (New-Object Drawing.PointF 40, 74), (New-Object Drawing.PointF 82, 28)))
}

New-Glyph 'Conhecimento' { param($g, $b)
    # open book
    Poly $g $b @(8,24, 46,30, 48,86, 8,80)
    Poly $g $b @(92,24, 54,30, 52,86, 92,80)
    Clear-Glyph $g { param($c)
        $pen = New-Object Drawing.Pen ([Drawing.Color]::Transparent), 3
        foreach ($y in 42, 54, 66) { $g.DrawLine($pen, 16, $y, 40, ($y + 3)); $g.DrawLine($pen, 84, $y, 60, ($y + 3)) }
    }
}

Get-ChildItem $Out | Select-Object -ExpandProperty Name
