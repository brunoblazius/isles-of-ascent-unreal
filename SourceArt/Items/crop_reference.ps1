# Crops item drawings out of a reference sheet into square 1024 px references, padded with the sheet's
# background colour, for Meshy image-to-3D.
param([string]$Source, [string]$OutDir)
Add-Type -AssemblyName System.Drawing

# Boxes on SourceArt/Items/Reference/REF_Ferramentas_Pedra_Sheet.png (1672x941).
$Crops = @(
    @{ Name = 'REF_Picareta_Pedra'; X = 80; Y = 160; W = 360; H = 660 },
    @{ Name = 'REF_Machado_Pedra'; X = 555; Y = 220; W = 245; H = 595 },
    @{ Name = 'REF_Pa_Pedra'; X = 920; Y = 15; W = 205; H = 805 },
    @{ Name = 'REF_Martelo_Pedra'; X = 1220; Y = 335; W = 285; H = 480 }
)

New-Item -ItemType Directory -Force $OutDir | Out-Null
$img = New-Object Drawing.Bitmap $Source
$bg = $img.GetPixel(20, 20)
foreach ($c in $Crops) {
    $size = 1024
    $bmp = New-Object Drawing.Bitmap $size, $size
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = 'HighQualityBicubic'
    $g.Clear($bg)
    $scale = [Math]::Min(($size - 80.0) / $c.W, ($size - 80.0) / $c.H)
    $dw = $c.W * $scale
    $dh = $c.H * $scale
    $dst = [Drawing.RectangleF]::new(($size - $dw) / 2, ($size - $dh) / 2, $dw, $dh)
    $src = [Drawing.RectangleF]::new($c.X, $c.Y, $c.W, $c.H)
    $g.DrawImage($img, $dst, $src, [Drawing.GraphicsUnit]::Pixel)
    $bmp.Save((Join-Path $OutDir "$($c.Name).png"))
    $g.Dispose(); $bmp.Dispose()
}
$img.Dispose()
