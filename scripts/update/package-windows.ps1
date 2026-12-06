param(
  [string]$BuildDir = "build",
  [string]$OutputDir = "dist"
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$stage = Join-Path $root '.ota-stage-windows'
$out = Join-Path $root $OutputDir
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $stage,$out | Out-Null
cmake --install (Join-Path $root $BuildDir) --prefix $stage
if ($LASTEXITCODE -ne 0) { throw 'cmake --install falhou' }
$archive = Join-Path $out 'burpos-stable-windows-x64.zip'
Remove-Item $archive -Force -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive -CompressionLevel Optimal
Write-Host "Release asset criado: $archive"
Write-Host 'Publique este ZIP em uma GitHub Release Stable. O GitHub deve exibir digest sha256 para o asset.'
