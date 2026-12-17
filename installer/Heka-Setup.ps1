# ============================================================================
#  Heka v1.1.0 - one-command Windows setup (voice edition)
#
#  Heka is voice-only. This installs everything it needs to hear and speak:
#    1. Creates C:\Heka (program, brain\, voice\)
#    2. Finds or downloads the llama.cpp engine (CPU, no GPU needed)
#    3. Reads your machine and downloads the brain that FITS it
#    4. Downloads its ears (whisper.cpp, ~100 languages understood) and
#       its mouths (Piper, 19 languages spoken out of the box)
#    5. Builds Heka from source (needs MSVC Build Tools + CMake)
#
#  The naming ritual happens inside the app - by voice, not by typing.
#  Autostart is decided by spoken consent inside the app.
# ============================================================================
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Install = "C:\Heka"
$Brain   = "$Install\brain"
$Voice   = "$Install\voice"
New-Item -ItemType Directory -Force -Path $Install, $Brain, $Voice, "$Voice\piper", "$Install\src" | Out-Null

Write-Host ""
Write-Host "  HEKA SETUP - voice edition" -ForegroundColor Cyan
Write-Host "  --------------------------" -ForegroundColor Cyan

# --- 1. engine (llama-server.exe) -------------------------------------------
Write-Host "==> 1/6 Engine" -ForegroundColor Cyan
$server = @("$Brain\llama-server.exe", "C:\Max\llama-server.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1

if (-not $server) {
    Write-Host "    engine not found - downloading llama.cpp (CPU build)..." -ForegroundColor DarkGray
    try {
        $rel = Invoke-RestMethod "https://api.github.com/repos/ggml-org/llama.cpp/releases/latest"
        $asset = $rel.assets |
            Where-Object { $_.name -match "bin-win-cpu-x64.*\.zip$" -or $_.name -match "bin-win64.*\.zip$" } |
            Select-Object -First 1
        if (-not $asset) { throw "no matching asset in latest release" }
        Write-Host "    $($asset.name)" -ForegroundColor DarkGray
        $zip = "$Install\engine.zip"
        Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip
        Expand-Archive $zip -DestinationPath "$Install\engine_tmp" -Force
        $found = Get-ChildItem "$Install\engine_tmp" -Recurse -Filter llama-server.exe |
            Select-Object -First 1
        if (-not $found) { throw "llama-server.exe not inside the archive" }
        Copy-Item $found.FullName "$Brain\llama-server.exe" -Force
        Remove-Item "$Install\engine_tmp" -Recurse -Force
        Remove-Item $zip -Force
        $server = "$Brain\llama-server.exe"
    } catch {
        Write-Host "    automatic engine download failed: $($_.Exception.Message)" -ForegroundColor Yellow
        Write-Host "    Get llama-server.exe from:" -ForegroundColor Yellow
        Write-Host "      https://github.com/ggml-org/llama.cpp/releases" -ForegroundColor Yellow
        Write-Host "    and place it in: $Brain" -ForegroundColor Yellow
        exit 1
    }
}
Write-Host "    engine: $server" -ForegroundColor Green

# --- 2. brain that fits the body --------------------------------------------
Write-Host "==> 2/6 Brain (fitted to this machine)" -ForegroundColor Cyan
$ram = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1)
$have = Get-ChildItem $Brain -Filter *.gguf -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $have) {
    $have = Get-ChildItem "C:\Max" -Filter *.gguf -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($have) { Copy-Item $have.FullName "$Brain\$($have.Name)" }
    $have = Get-ChildItem $Brain -Filter *.gguf | Select-Object -First 1
}

if (-not $have) {
    if ($ram -ge 15) {
        $modelUrl = "https://huggingface.co/bartowski/Qwen_Qwen3-8B-GGUF/resolve/main/Qwen_Qwen3-8B-Q4_K_M.gguf"
        $modelName = "qwen3-8b-instruct-q4_k_m.gguf"
    } elseif ($ram -ge 6) {
        $modelUrl = "https://huggingface.co/bartowski/Qwen_Qwen3-4B-Instruct-2507-GGUF/resolve/main/Qwen_Qwen3-4B-Instruct-2507-Q4_K_M.gguf"
        $modelName = "qwen3-4b-instruct-q4_k_m.gguf"
    } else {
        $modelUrl = "https://huggingface.co/bartowski/Llama-3.2-1B-Instruct-GGUF/resolve/main/Llama-3.2-1B-Instruct-Q4_K_M.gguf"
        $modelName = "llama-3.2-1b-instruct-q4_k_m.gguf"
    }
    Write-Host "    ${ram} GB RAM -> downloading $modelName (~1-5 GB, one time)..." -ForegroundColor DarkGray
    Invoke-WebRequest -Uri $modelUrl -OutFile "$Brain\$modelName"
    $have = Get-Item "$Brain\$modelName"
}
Write-Host "    brain: $($have.Name)" -ForegroundColor Green

# --- 3. ears (whisper.cpp, Arabic + English) ---------------------------------
Write-Host "==> 3/6 Ears (speech to text)" -ForegroundColor Cyan
if (-not (Test-Path "$Voice\whisper-cli.exe")) {
    Write-Host "    downloading whisper.cpp..." -ForegroundColor DarkGray
    Invoke-WebRequest -Uri "https://github.com/ggml-org/whisper.cpp/releases/download/b5907/whisper-bin-x64.zip" -OutFile "$Voice\whisper.zip"
    Expand-Archive "$Voice\whisper.zip" -DestinationPath "$Voice\whisper_tmp" -Force
    Get-ChildItem "$Voice\whisper_tmp" -Recurse -File | Move-Item -Destination $Voice -Force
    Remove-Item "$Voice\whisper_tmp" -Recurse -Force
    Remove-Item "$Voice\whisper.zip" -Force
}
if (-not (Test-Path "$Voice\ggml-base.bin")) {
    Write-Host "    downloading the multilingual listening model (Arabic + English)..." -ForegroundColor DarkGray
    Invoke-WebRequest -Uri "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin" -OutFile "$Voice\ggml-base.bin"
}
Write-Host "    ears ready" -ForegroundColor Green

# --- 4. mouths (piper + world voice pack) ------------------------------------
Write-Host "==> 4/6 Mouths (text to speech)" -ForegroundColor Cyan
if (-not (Test-Path "$Voice\piper\piper.exe")) {
    Write-Host "    downloading piper..." -ForegroundColor DarkGray
    Invoke-WebRequest -Uri "https://github.com/rhasspy/piper/releases/download/2023.11.14-2/piper_windows_amd64.zip" -OutFile "$Voice\piper.zip"
    Expand-Archive "$Voice\piper.zip" -DestinationPath "$Voice\piper_tmp" -Force
    Move-Item "$Voice\piper_tmp\piper\*" "$Voice\piper\" -Force
    Remove-Item "$Voice\piper_tmp" -Recurse -Force
    Remove-Item "$Voice\piper.zip" -Force
}
$VoiceBase = "https://huggingface.co/rhasspy/piper-voices/resolve/main"
$VoicePack = @(
    "en/en_US/lessac/medium/en_US-lessac-medium",
    "en/en_GB/alan/medium/en_GB-alan-medium",
    "en/en_US/ryan/high/en_US-ryan-high",
    "en/en_GB/northern_english_male/medium/en_GB-northern_english_male-medium",
    "en/en_US/amy/medium/en_US-amy-medium",
    "en/en_US/hfc_female/medium/en_US-hfc_female-medium",
    "ar/ar_JO/kareem/medium/ar_JO-kareem-medium",
    "de/de_DE/thorsten/medium/de_DE-thorsten-medium",
    "fr/fr_FR/siwis/medium/fr_FR-siwis-medium",
    "es/es_ES/sharvard/medium/es_ES-sharvard-medium",
    "it/it_IT/paola/medium/it_IT-paola-medium",
    "ru/ru_RU/dmitri/medium/ru_RU-dmitri-medium",
    "pt/pt_BR/faber/medium/pt_BR-faber-medium",
    "tr/tr_TR/dfki/medium/tr_TR-dfki-medium",
    "zh/zh_CN/huayan/medium/zh_CN-huayan-medium",
    "ja/ja_JP/hi_fi_captain/medium/ja_JP-hi_fi_captain-medium",
    "fa/fa_IR/amir/medium/fa_IR-amir-medium",
    "el/el_GR/rapunzelina/low/el_GR-rapunzelina-low",
    "hi/hi_IN/pratham/medium/hi_IN-pratham-medium",
    "uk/uk_UA/ukrainian_tts/medium/uk_UA-ukrainian_tts-medium",
    "vi/vi_VN/vais1000/medium/vi_VN-vais1000-medium",
    "th/th_TH/tsync2/medium/th_TH-tsync2-medium",
    "sw/sw_CD/lanfrica/medium/sw_CD-lanfrica-medium"
)
foreach ($vp in $VoicePack) {
    $vname = ($vp -split "/")[-1]
    if (-not (Test-Path "$Voice\piper\$vname.onnx")) {
        Write-Host "    downloading voice $vname..." -ForegroundColor DarkGray
        Invoke-WebRequest -Uri "$VoiceBase/$vp.onnx" -OutFile "$Voice\piper\$vname.onnx"
        Invoke-WebRequest -Uri "$VoiceBase/$vp.onnx.json" -OutFile "$Voice\piper\$vname.onnx.json"
    }
}
Write-Host "    mouths ready (19 languages)" -ForegroundColor Green

# --- 5. source ---------------------------------------------------------------
Write-Host "==> 5/6 Source" -ForegroundColor Cyan
$repoSrc = "$PSScriptRoot\..\src\heka.cpp"
$repoCMake = "$PSScriptRoot\..\CMakeLists.txt"
if (-not (Test-Path $repoSrc)) {
    $repoSrc = "$Install\src\heka.cpp"
    if (-not (Test-Path $repoSrc)) {
        Write-Host "    heka.cpp not found - run this script from the repository folder." -ForegroundColor Red
        exit 1
    }
}
Copy-Item (Resolve-Path $repoSrc) "$Install\src\heka.cpp" -Force
if (Test-Path (Resolve-Path $repoCMake -ErrorAction SilentlyContinue)) {
    Copy-Item (Resolve-Path $repoCMake) "$Install\CMakeLists.txt" -Force
}
Write-Host "    source staged in $Install\src" -ForegroundColor DarkGray

# --- 6. build ----------------------------------------------------------------
Write-Host "==> 6/6 Build" -ForegroundColor Cyan
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if (-not $cmake) {
    Write-Host "    CMake not found on this machine." -ForegroundColor Yellow
    Write-Host "    Option A: install 'Visual Studio Build Tools' (C++ workload) + CMake, rerun." -ForegroundColor Yellow
    Write-Host "    Option B: download the prebuilt heka.exe from the Releases page." -ForegroundColor Yellow
    Write-Host "    (engine, brain, ears and mouths above are already installed - nothing is wasted)" -ForegroundColor DarkGray
    exit 1
}
Set-Location $Install
cmake -B build 2>&1 | Out-Null
cmake --build build --config Release
if ($LASTEXITCODE -ne 0) {
    Write-Host "    BUILD FAILED - send the errors above to support." -ForegroundColor Red
    exit 1
}
$exe = "$Install\build\Release\heka.exe"
Write-Host "    built: $exe" -ForegroundColor Green

# --- shortcuts ---------------------------------------------------------------
$desktop = [Environment]::GetFolderPath("Desktop")
$ws = New-Object -ComObject WScript.Shell
$lnk = $ws.CreateShortcut("$desktop\Heka.lnk")
$lnk.TargetPath = $exe
$lnk.Description = "Heka - the AI you name out loud"
$lnk.Save()
Write-Host "    desktop shortcut created" -ForegroundColor DarkGray

Write-Host ""
Write-Host "  DONE. Launch Heka, press Ctrl+Alt+J, and SPEAK its name." -ForegroundColor Green
Write-Host "  There is nothing to type. Not now, not ever." -ForegroundColor Green
Write-Host "  Nothing runs at startup unless you SAY yes, out loud." -ForegroundColor DarkGray
