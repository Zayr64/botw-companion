# Joins the tiles of a 12000x10000 map into the chunks of the optional high-resolution map (map-hd/): 12x10 JPEG files
# of up to 1024 px, <column>_<row>.jpg, and map-hd.txt. Windows only (GDI+). tools/map_dds.cpp makes the .dds of each.
#
#   powershell -NoProfile -File tools/make_map_hd.ps1 <tiles folder> <output folder>
#
# The tiles are 256 px, <column>/<row>.png from the top left (47 x 40; a missing one stays black). The map is the game's
# picture, so neither the tiles nor the output go into this repository.
param([Parameter(Mandatory)][string]$Tiles, [Parameter(Mandatory)][string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName PresentationCore
$ErrorActionPreference = 'Stop'

# Some tiles are WebP with a .png name: GDI+ does not read it, WIC does.
function Read-Tile([string]$path) {
    $bytes = [System.IO.File]::ReadAllBytes($path)
    if ([System.Text.Encoding]::ASCII.GetString($bytes, 0, 4) -eq 'RIFF') {
        $decoder = [System.Windows.Media.Imaging.BitmapDecoder]::Create(
            [System.IO.MemoryStream]::new($bytes), 'PreservePixelFormat', 'OnLoad')
        $encoder = [System.Windows.Media.Imaging.PngBitmapEncoder]::new()
        $encoder.Frames.Add($decoder.Frames[0])
        $png = [System.IO.MemoryStream]::new()
        $encoder.Save($png)
        $png.Position = 0
        return [System.Drawing.Image]::FromStream($png)
    }
    return [System.Drawing.Image]::FromStream([System.IO.MemoryStream]::new($bytes))
}

$MapW = 12000; $MapH = 10000; $Chunk = 1024; $Tile = 256; $PerChunk = $Chunk / $Tile
$Cols = [math]::Ceiling($MapW / $Chunk); $Rows = [math]::Ceiling($MapH / $Chunk)
New-Item -ItemType Directory -Force $Out | Out-Null
$Tiles = (Resolve-Path $Tiles).Path; $Out = (Resolve-Path $Out).Path

$codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
$quality = [System.Drawing.Imaging.EncoderParameters]::new(1)
$quality.Param[0] = [System.Drawing.Imaging.EncoderParameter]::new([System.Drawing.Imaging.Encoder]::Quality, [long]90)

$missing = 0
for ($r = 0; $r -lt $Rows; $r++) {
    for ($c = 0; $c -lt $Cols; $c++) {
        $w = [math]::Min($Chunk, $MapW - $c * $Chunk); $h = [math]::Min($Chunk, $MapH - $r * $Chunk)
        $bitmap = [System.Drawing.Bitmap]::new($w, $h, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
        $g = [System.Drawing.Graphics]::FromImage($bitmap)
        $g.InterpolationMode = 'NearestNeighbor'; $g.PixelOffsetMode = 'Half'
        $g.Clear([System.Drawing.Color]::Black)
        for ($ty = 0; $ty -lt $PerChunk; $ty++) {
            for ($tx = 0; $tx -lt $PerChunk; $tx++) {
                if ($tx * $Tile -ge $w -or $ty * $Tile -ge $h) { continue }
                $file = Join-Path $Tiles "$($c * $PerChunk + $tx)\$($r * $PerChunk + $ty).png"
                if (-not (Test-Path $file)) { $missing++; continue }
                $image = Read-Tile $file
                $g.DrawImage($image, [System.Drawing.Rectangle]::new($tx * $Tile, $ty * $Tile, $Tile, $Tile))
                $image.Dispose()
            }
        }
        $bitmap.Save((Join-Path $Out ('{0:00}_{1:00}.jpg' -f $c, $r)), $codec, $quality)
        $g.Dispose(); $bitmap.Dispose()
    }
}
[System.IO.File]::WriteAllText((Join-Path $Out 'map-hd.txt'), "BOTW_UNEXPLORED_MAP_HD`n1`n$MapW $MapH $Chunk`n")
$files = Get-ChildItem $Out -Filter '*.jpg'
"chunks: $($files.Count)  size: $([math]::Round(($files | Measure-Object Length -Sum).Sum / 1MB, 1)) MB  missing tiles: $missing"
