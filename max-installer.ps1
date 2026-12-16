# ============================================
#  MAX installer - fully local AI, no API keys
# ============================================
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # way faster downloads

$Root      = "C:\Max"
$LlamaZip  = "$Root\llama.zip"
$ModelFile = "Llama-3.2-3B-Instruct-Q4_K_M.gguf"

$LlamaUrl  = "https://github.com/ggml-org/llama.cpp/releases/download/b13385/llama-b13385-bin-win-cpu-x64.zip"
$ModelUrl  = "https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF/resolve/main/Llama-3.2-3B-Instruct-Q4_K_M.gguf"

New-Item -ItemType Directory -Force -Path $Root | Out-Null

Write-Host "==> 1/4 Downloading llama.cpp engine..." -ForegroundColor Cyan
if (!(Test-Path $LlamaZip)) { Invoke-WebRequest -Uri $LlamaUrl -OutFile $LlamaZip }

Write-Host "==> 2/4 Extracting engine..." -ForegroundColor Cyan
Expand-Archive -Path $LlamaZip -DestinationPath $Root -Force
$BinDir = Split-Path (Get-ChildItem $Root -Recurse -Filter llama-server.exe |
                      Select-Object -First 1).FullName

Write-Host "==> 3/4 Downloading Max's brain (~2 GB, be patient)..." -ForegroundColor Cyan
if (!(Test-Path "$BinDir\$ModelFile")) {
    Invoke-WebRequest -Uri $ModelUrl -OutFile "$BinDir\$ModelFile"
}

Write-Host "==> 4/4 Creating Start Max launcher..." -ForegroundColor Cyan
@'
@echo off
cd /d "%~dp0"
start "" http://127.0.0.1:8080
llama-server.exe -m Llama-3.2-3B-Instruct-Q4_K_M.gguf -c 4096 --threads 4 --host 127.0.0.1 --port 8080
'@ | Out-File -FilePath "$BinDir\Start Max.bat" -Encoding ascii

Write-Host ""
Write-Host "DONE. Max is installed in $Root" -ForegroundColor Green
Write-Host "Double-click  '$BinDir\Start Max.bat'  to wake him up."
