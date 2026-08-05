$ErrorActionPreference = "Stop"

Write-Host "1. Running layering check..."
python tools/check_layering.py
if ($LASTEXITCODE -ne 0) { Write-Error "Layering check failed"; exit 1 }

Write-Host "2. Running status sync check..."
python tools/check_status_sync.py
if ($LASTEXITCODE -ne 0) { Write-Error "Status sync check failed"; exit 1 }

Write-Host "3. Building all 5 board environments..."
$envs = @('lcd_085', 'touch_lcd_154', 'epaper_154', 'amoled_206', 'geek')
foreach ($e in $envs) {
    Write-Host "   Building env: $e..."
    pio run -e $e
    if ($LASTEXITCODE -ne 0) { Write-Error "Build failed for environment: $e"; exit 1 }
}

Write-Host "All static checks & multi-env builds PASSED successfully!"
