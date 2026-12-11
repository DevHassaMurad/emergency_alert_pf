# make_logo.ps1 - draws the MonitorEveryPart logo and saves:
#   resources\app.ico                    (icon inside the exe, sizes 16-256 px)
#   docs\logo\MonitorEveryPart_logo.png  (512 px icon for documents and posters)
#   docs\logo\MonitorEveryPart_wordmark.png (icon + name, for headers and covers)
#
# The logo: a red rounded square (emergency) with a white pulse line
# (monitoring) that ends in two sound-wave arcs (noise).
# Run:  powershell -ExecutionPolicy Bypass -File resources\make_logo.ps1

Add-Type -AssemblyName System.Drawing
$root = Split-Path -Parent $PSScriptRoot

# Draws the icon at the given pixel size and returns a Bitmap.
function New-LogoBitmap([int]$size) {
    $bmp = New-Object Drawing.Bitmap $size, $size
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.PixelOffsetMode = 'HighQuality'
    $s = $size / 256.0                          # all numbers below are for a 256 px design

    # Rounded square with a soft red gradient
    $r = 56 * $s; $w = $size - 1
    $path = New-Object Drawing.Drawing2D.GraphicsPath
    $path.AddArc(0, 0, 2*$r, 2*$r, 180, 90)
    $path.AddArc($w - 2*$r, 0, 2*$r, 2*$r, 270, 90)
    $path.AddArc($w - 2*$r, $w - 2*$r, 2*$r, 2*$r, 0, 90)
    $path.AddArc(0, $w - 2*$r, 2*$r, 2*$r, 90, 90)
    $path.CloseFigure()
    $top = [Drawing.Color]::FromArgb(255, 0xEC, 0x4A, 0x3F)
    $bottom = [Drawing.Color]::FromArgb(255, 0xB3, 0x26, 0x1E)
    $fill = New-Object Drawing.Drawing2D.LinearGradientBrush ([Drawing.PointF]::new(0, 0)), ([Drawing.PointF]::new(0, $size)), $top, $bottom
    $g.FillPath($fill, $path)

    # Small icons get a thicker line so they stay readable
    $thick = if ($size -le 24) { 26 } elseif ($size -le 48) { 21 } else { 17 }
    $pen = New-Object Drawing.Pen ([Drawing.Color]::White), ($thick * $s)
    $pen.StartCap = 'Round'; $pen.EndCap = 'Round'; $pen.LineJoin = 'Round'

    # Pulse line (heartbeat style)
    $pts = @(@(34,138), @(76,138), @(94,98), @(116,178), @(138,70), @(158,138), @(172,138))
    $points = foreach ($p in $pts) { [Drawing.PointF]::new($p[0] * $s, $p[1] * $s) }
    $g.DrawLines($pen, [Drawing.PointF[]]$points)

    # Two sound-wave arcs to the right of the pulse (left out on tiny icons)
    if ($size -gt 24) {
        foreach ($radius in @(30, 58)) {
            $x = (172 - $radius) * $s; $y = (138 - $radius) * $s; $d = 2 * $radius * $s
            $g.DrawArc($pen, $x, $y, $d, $d, -48, 96)
        }
    }
    $g.Dispose()
    return $bmp
}

# Returns the PNG bytes of a bitmap.
function Get-PngBytes($bmp) {
    $ms = New-Object IO.MemoryStream
    $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png)
    return $ms.ToArray()
}

# ---- app.ico: an ICO file is a small header plus one PNG per size ----
$sizes = @(16, 20, 24, 32, 40, 48, 64, 128, 256)
$images = New-Object 'System.Collections.Generic.List[byte[]]'
foreach ($size in $sizes) { $images.Add((Get-PngBytes (New-LogoBitmap $size))) }
$ico = New-Object IO.MemoryStream
$bw = New-Object IO.BinaryWriter $ico
$bw.Write([UInt16]0); $bw.Write([UInt16]1); $bw.Write([UInt16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $dim = if ($sizes[$i] -ge 256) { 0 } else { $sizes[$i] }   # 0 means 256
    $bw.Write([Byte]$dim); $bw.Write([Byte]$dim); $bw.Write([Byte]0); $bw.Write([Byte]0)
    $bw.Write([UInt16]1); $bw.Write([UInt16]32)
    $bw.Write([UInt32]$images[$i].Length); $bw.Write([UInt32]$offset)
    $offset += $images[$i].Length
}
foreach ($img in $images) { $bw.Write($img) }
[IO.File]::WriteAllBytes((Join-Path $root 'resources\app.ico'), $ico.ToArray())

# ---- PNGs for documents ----
$logoDir = Join-Path $root 'docs\logo'
New-Item -ItemType Directory -Force $logoDir | Out-Null
(New-LogoBitmap 512).Save((Join-Path $logoDir 'MonitorEveryPart_logo.png'), [Drawing.Imaging.ImageFormat]::Png)

# Wordmark: icon on the left, "MonitorEveryPart" and a tagline on the right
$wm = New-Object Drawing.Bitmap 1080, 300
$g = [Drawing.Graphics]::FromImage($wm)
$g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'
$g.DrawImage((New-LogoBitmap 240), 30, 30, 240, 240)
$dark = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 0x1F, 0x29, 0x33))
$red = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 0xD9, 0x30, 0x25))
$muted = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 0x6B, 0x76, 0x80))
$big = New-Object Drawing.Font 'Segoe UI Semibold', 78, ([Drawing.FontStyle]::Regular), ([Drawing.GraphicsUnit]::Pixel)
$small = New-Object Drawing.Font 'Segoe UI', 34, ([Drawing.FontStyle]::Regular), ([Drawing.GraphicsUnit]::Pixel)
$g.DrawString('Monitor', $big, $dark, 300, 52)
$w1 = $g.MeasureString('Monitor', $big).Width - 30
$g.DrawString('EveryPart', $big, $red, 300 + $w1, 52)
$g.DrawString('Smart Emergency Response & Noise Monitoring', $small, $muted, 306, 168)
$g.Dispose()
$wm.Save((Join-Path $logoDir 'MonitorEveryPart_wordmark.png'), [Drawing.Imaging.ImageFormat]::Png)

Write-Host "Logo files written."
