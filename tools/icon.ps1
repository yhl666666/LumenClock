# Build a multi-resolution program icon from a circular dial and two hands.
Add-Type -AssemblyName System.Drawing
$scales = @(16, 20, 32, 48, 128)
$images = [Collections.Generic.List[byte[]]]::new()
foreach ($size in $scales) {
    $canvas = [Drawing.Bitmap]::new($size, $size)
    $g = [Drawing.Graphics]::FromImage($canvas)
    $g.SmoothingMode = 'AntiAlias'
    $g.ScaleTransform($size/100, $size/100)
    $brush = [Drawing.Drawing2D.LinearGradientBrush]::new(
        [Drawing.Point]::new(22,0), [Drawing.Point]::new(70,98),
        [Drawing.Color]::FromArgb(65,215,250),[Drawing.Color]::FromArgb(53,50,194))
    $g.FillEllipse($brush,2,2,96,96)
    $pen = [Drawing.Pen]::new([Drawing.Color]::White, 7)
    $pen.StartCap = 'Round'
    $pen.EndCap = 'Round'
    $g.DrawEllipse($pen,9,9,82,82)
    $pen.Width = 9
    $g.DrawLine($pen,50,50,50,26)
    $g.DrawLine($pen,50,50,69,61)
    $stream = [IO.MemoryStream]::new()
    $canvas.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    $images.Add($stream.ToArray())
    $stream.Dispose()
    $g.Dispose()
    $canvas.Dispose()
    $brush.Dispose()
    $pen.Dispose()
}
$writer = [IO.BinaryWriter]::new([IO.File]::Create("$PSScriptRoot\..\src\clock.ico"))
$writer.Write([uint16]0)
$writer.Write([uint16]1)
$writer.Write([uint16]$images.Count)
$offset = 6 + 16*$images.Count
for ($i=0; $i -lt $images.Count; $i++) {
    $writer.Write([byte]$scales[$i])
    $writer.Write([byte]$scales[$i])
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]32)
    $writer.Write([int]$images[$i].Length)
    $writer.Write([int]$offset)
    $offset += $images[$i].Length
}
foreach ($image in $images) { $writer.Write($image) }
$writer.Dispose()
