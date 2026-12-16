# ============================================================================
#  Heka v1.0.0 - one-command Windows setup
#
#  What it does
#    1. Creates C:\Heka (program + brain\ folder)
#    2. Finds or downloads the llama.cpp engine (CPU, no GPU needed)
#    3. Reads your machine and downloads the brain that FITS it
#    4. Builds Heka from source (needs MSVC Build Tools + CMake)
#    5. Leaves the naming ritual to the app - it will ask you itself
#
#  Nothing is installed silently. Autostart is decided INSIDE the app,
#  by you, at first contact.
# ============================================================================
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Install = "C:\Heka"
$Brain   = "$Install\brain"
New-Item -ItemType Directory -Force -Path $Install, $Brain, "$Install\src" | Out-Null

Write-Host ""
Write-Host "  HEKA SETUP" -ForegroundColor Cyan
Write-Host "  ----------------" -ForegroundColor Cyan

# --- 1. engine (llama-server.exe) -------------------------------------------
Write-Host "==> 1/5 Engine" -ForegroundColor Cyan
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
Write-Host "==> 2/5 Brain (fitted to this machine)" -ForegroundColor Cyan
$ram = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1)
$have = Get-ChildItem $Brain -Filter *.gguf -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $have) {
    $have = Get-ChildItem "C:\Max" -Filter *.gguf -ErrorAction SilentlyContinue |
        Select-Object -First 1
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

# --- 3. source ---------------------------------------------------------------
Write-Host "==> 3/5 Source" -ForegroundColor Cyan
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

# --- 4. build ----------------------------------------------------------------
Write-Host "==> 4/5 Build" -ForegroundColor Cyan
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if (-not $cmake) {
    Write-Host "    CMake not found on this machine." -ForegroundColor Yellow
    Write-Host "    Option A: install 'Visual Studio Build Tools' (C++ workload) + CMake, rerun." -ForegroundColor Yellow
    Write-Host "    Option B: download the prebuilt heka.exe from the Releases page." -ForegroundColor Yellow
    Write-Host "    (brain + engine above are already installed - nothing is wasted)" -ForegroundColor DarkGray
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

# --- 5. shortcuts --------------------------------------------------------------
Write-Host "==> 5/5 Finishing" -ForegroundColor Cyan
$desktop = [Environment]::GetFolderPath("Desktop")
$ws = New-Object -ComObject WScript.Shell
$lnk = $ws.CreateShortcut("$desktop\Heka.lnk")
$lnk.TargetPath = $exe
$lnk.Description = "Heka - your named, offline AI"
$lnk.Save()
Write-Host "    desktop shortcut created" -ForegroundColor DarkGray

Write-Host ""
Write-Host "  DONE. Launch Heka - it will ask you two things:" -ForegroundColor Green
Write-Host "  its name, and how it should talk. That's the whole ritual." -ForegroundColor Green
Write-Host "  Nothing runs at startup unless you say yes inside the app." -ForegroundColor DarkGray
