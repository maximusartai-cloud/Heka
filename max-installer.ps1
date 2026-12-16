# ============================================
#  MAX installer - fully local AI, no API keys
#  v2: engine + brain live directly in C:\Max,
#  console chat (no browser) + optional web UI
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

Write-Host "==> 2/4 Extracting engine to C:\Max\engine..." -ForegroundColor Cyan
Expand-Archive -Path $LlamaZip -DestinationPath "$Root\engine" -Force
$EngineDir = Split-Path (Get-ChildItem "$Root\engine" -Recurse -Filter llama-server.exe |
                         Select-Object -First 1).FullName

Write-Host "==> 3/4 Getting Max's brain (~2 GB, skipped if already downloaded)..." -ForegroundColor Cyan
if (!(Test-Path "$EngineDir\$ModelFile")) {
    $old = Get-ChildItem $Root -Recurse -Filter $ModelFile |
           Where-Object { $_.DirectoryName -notlike "$Root\engine*" } |
           Select-Object -First 1
    if ($old) {
        Write-Host "    Found an existing model from a previous install - moving it instead of re-downloading." -ForegroundColor Yellow
        Move-Item $old.FullName "$EngineDir\$ModelFile"
    } else {
        Invoke-WebRequest -Uri $ModelUrl -OutFile "$EngineDir\$ModelFile"
    }
}

Write-Host "==> 4/4 Creating launchers in C:\Max..." -ForegroundColor Cyan
@"
@echo off
title Max - fully local AI
cd /d "$EngineDir"
echo ============================================
echo   MAX - offline, unlimited, no API keys
echo   Type your message and press Enter.
echo   Type /exit to quit.
echo ============================================
llama-cli.exe -m $ModelFile -c 4096 --threads 4 -cnv
pause
"@ | Out-File -FilePath "$Root\Start Max.bat" -Encoding ascii

@"
@echo off
title Max - web UI (still 100 percent offline)
cd /d "$EngineDir"
start "" http://127.0.0.1:8080
llama-server.exe -m $ModelFile -c 4096 --threads 4 --host 127.0.0.1 --port 8080
pause
"@ | Out-File -FilePath "$Root\Start Max Web UI.bat" -Encoding ascii

Write-Host ""
Write-Host "DONE. Max lives in $Root" -ForegroundColor Green
Write-Host "  Start Max.bat        -> chat in a console window (no browser)"
Write-Host "  Start Max Web UI.bat -> same brain, browser window (also offline)"
