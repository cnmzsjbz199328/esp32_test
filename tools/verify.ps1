# Run gating tools
python tools/check_layering.py
if (-not $?) { exit 1 }

python tools/check_status_sync.py
if (-not $?) { exit 1 }

Write-Host "All static checks passed!"
