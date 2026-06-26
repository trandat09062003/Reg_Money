# Cai dat moi truong Arduino cho du an Gay Nguoi Mu
# Chay: powershell -ExecutionPolicy Bypass -File scripts\install_arduino_deps.ps1

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$Cfg = Join-Path $env:USERPROFILE ".arduinoIDE\arduino-cli.yaml"
$LibSrc = Join-Path $ProjectRoot "libraries\gay_nguoi_mu_vnd_inferencing"
$LibDst = $LibSrc

Write-Host "=== Gay Nguoi Mu - Cai dat Arduino ===" -ForegroundColor Cyan

if (-not (Get-Command arduino-cli -ErrorAction SilentlyContinue)) {
    Write-Host "LOI: Chua co arduino-cli. Cai Arduino IDE 2 hoac arduino-cli truoc." -ForegroundColor Red
    exit 1
}

Write-Host "[1/3] Cap nhat ESP32 core..."
arduino-cli core update-index --config-file $Cfg
arduino-cli core install esp32:esp32 --config-file $Cfg

Write-Host "[2/3] Kiem tra library Edge Impulse..."
if (-not (Test-Path $LibDst)) {
    Write-Host "LOI: Khong tim thay $LibDst" -ForegroundColor Red
    Write-Host "Giai nen ZIP tu Edge Impulse vao libraries/gay_nguoi_mu_vnd_inferencing" -ForegroundColor Yellow
    exit 1
}

Write-Host "[3/3] Kiem tra bien dich..."
$fqbn = "esp32:esp32:esp32s3:PSRAM=opi,PartitionScheme=huge_app,FlashMode=qio,FlashSize=16M"
arduino-cli compile --config-file $Cfg --fqbn $fqbn (Join-Path $ProjectRoot "firmware\currency_detector")
arduino-cli compile --config-file $Cfg --fqbn $fqbn (Join-Path $ProjectRoot "firmware\collect_images")

Write-Host ""
Write-Host "XONG! Mo Arduino IDE, chon board ESP32S3 Dev Module:" -ForegroundColor Green
Write-Host "  PSRAM: OPI PSRAM | Flash: 16MB | Partition: Huge APP"
Write-Host "  Sketch 1: firmware\currency_detector\currency_detector.ino"
Write-Host "  Sketch 2: firmware\collect_images\collect_images.ino"
