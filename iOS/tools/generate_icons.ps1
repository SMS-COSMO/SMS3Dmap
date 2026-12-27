param(
    [string]$Source = (Join-Path $PSScriptRoot "AppIconSource.png"),
    [string]$Destination = (Join-Path $PSScriptRoot "..\iOS\Assets.xcassets\AppIcon.appiconset")
)

Add-Type -AssemblyName System.Drawing
$image = [System.Drawing.Image]::FromFile($Source)
New-Item -ItemType Directory -Force -Path $Destination | Out-Null

try {
    foreach ($size in 20, 29, 40, 58, 60, 76, 80, 87, 120, 152, 167, 180, 1024) {
        $bitmap = New-Object System.Drawing.Bitmap($size, $size)
        try {
            $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
            try {
                $graphics.Clear([System.Drawing.Color]::White)
                $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $graphics.DrawImage($image, 0, 0, $size, $size)
            } finally {
                $graphics.Dispose()
            }
            $path = Join-Path $Destination "AppIcon-$size.png"
            $bitmap.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $bitmap.Dispose()
        }
    }
} finally {
    $image.Dispose()
}
