# ============================================================================
#  Add-Voice.ps1 - give Heka any Piper voice, including YOUR OWN custom voice
#
#  Usage (from any PowerShell):
#    .\Add-Voice.ps1 -Path "en/en_GB/alan/medium/en_GB-alan-medium"
#    .\Add-Voice.ps1 -Path "ar/ar_JO/kareem/medium/ar_JO-kareem-medium" -Main
#
#  -Path is the voice's path inside the piper-voices repository on Hugging
#  Face (https://huggingface.co/rhasspy/piper-voices/tree/main). Browse it,
#  pick any language/accent, copy its path, paste it here. Done.
#
#  CUSTOM VOICE (a voice trained to sound like a specific person):
#    Put the two files (MyVoice.onnx and MyVoice.onnx.json) into
#    C:\Heka\voice\piper, then add a line "voice=MyVoice.onnx" to
#    C:\Heka\soul.ini and restart Heka. That voice becomes THE voice for
#    its language; other languages keep their native voices.
# ============================================================================

param(
    [Parameter(Mandatory = $true)][string]$Path,
    [switch]$Main
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Heka = "C:\Heka"
$PiperDir = "$Heka\voice\piper"
$Base = "https://huggingface.co/rhasspy/piper-voices/resolve/main"

if (-not (Test-Path $PiperDir)) {
    Write-Host "Heka's voice folder was not found at $PiperDir" -ForegroundColor Red
    Write-Host "Install Heka first (run Heka-Setup.ps1)." -ForegroundColor Red
    exit 1
}

if ($Path -match '\.onnx$') { $Path = $Path -replace '\.onnx$', '' }
$Name = ($Path -split "/")[-1]

Write-Host "Downloading voice $Name..." -ForegroundColor Cyan
Invoke-WebRequest -Uri "$Base/$Path.onnx" -OutFile "$PiperDir\$Name.onnx"
Invoke-WebRequest -Uri "$Base/$Path.onnx.json" -OutFile "$PiperDir\$Name.onnx.json"
Write-Host "Voice installed: $Name" -ForegroundColor Green

if ($Main) {
    $Ini = "$Heka\soul.ini"
    if (Test-Path $Ini) {
        $lines = Get-Content $Ini | Where-Object { $_ -notmatch '^voice=' }
        Set-Content -Path $Ini -Value ($lines + "voice=$Name")
        Write-Host "Set as Heka's MAIN voice. Restart Heka to hear it." -ForegroundColor Green
    } else {
        Write-Host "soul.ini not found yet - the voice is installed;" -ForegroundColor Yellow
        Write-Host "add 'voice=$Name' to $Ini after Heka's first run." -ForegroundColor Yellow
    }
}

Write-Host ""
Write-Host "Restart Heka. Every Piper voice on Hugging Face works this way." -ForegroundColor Cyan
