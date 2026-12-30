# Wrap a raw firmware image into a UF2 file for the NightClock v1d bootloader
# (fw/nightclock-2-boot). Run by the post-build step in CMakeLists.txt:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File make-uf2.ps1 `
#       -In nightclock-2.bin -Out nightclock-2.uf2
#
# UF2 is a sequence of 512-byte blocks, each carrying 256 bytes of payload and
# its own target address, so the bootloader can flash blocks in any order.

param(
    [Parameter(Mandatory = $true)][string]$In,
    [Parameter(Mandatory = $true)][string]$Out,
    [uint32]$Base   = 0x08002000,   # APP_BASE in the bootloader's config.h
    [uint32]$Family = 0x6E63D052    # UF2_FAMILY_ID in the bootloader's config.h
)

$ErrorActionPreference = 'Stop'
$payload = 256

$image = [System.IO.File]::ReadAllBytes((Resolve-Path $In))
if ($image.Length -eq 0) { throw "Empty image: $In" }
$numBlocks = [int][math]::Ceiling($image.Length / $payload)

$stream = New-Object System.IO.MemoryStream
$writer = New-Object System.IO.BinaryWriter($stream)
for ($i = 0; $i -lt $numBlocks; $i++) {
    $writer.Write([uint32]0x0A324655)             # magic "UF2\n"
    $writer.Write([uint32]0x9E5D5157L)            # magic (L: PowerShell 5.1 reads a bare 0x9E5D5157 as a negative Int32)
    $writer.Write([uint32]0x00002000)             # flags: family ID present
    $writer.Write([uint32]($Base + $i * $payload))
    $writer.Write([uint32]$payload)
    $writer.Write([uint32]$i)
    $writer.Write([uint32]$numBlocks)
    $writer.Write([uint32]$Family)

    $data = New-Object byte[] 476                 # zero padded
    $count = [math]::Min($payload, $image.Length - $i * $payload)
    [System.Array]::Copy($image, $i * $payload, $data, 0, $count)
    $writer.Write($data)

    $writer.Write([uint32]0x0AB16F30)             # final magic
}
$writer.Flush()
$outPath = Join-Path (Get-Location) $Out
if ([System.IO.Path]::IsPathRooted($Out)) { $outPath = $Out }
[System.IO.File]::WriteAllBytes($outPath, $stream.ToArray())
Write-Host ("UF2: {0} bytes -> {1} blocks -> {2}" -f $image.Length, $numBlocks, $outPath)
