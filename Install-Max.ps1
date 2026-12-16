# ============================================================
#  THE MAX SETUP WIZARD
#  Download, double-click "Install Max.bat", click Next a few
#  times - and this laptop becomes Max.
# ============================================================
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName PresentationFramework

$script:InstallDir  = Join-Path $env:USERPROFILE "max"
$script:RepoZipUrl  = "https://github.com/maximusartai-cloud/Max/archive/refs/heads/main.zip"
$script:Failed      = $false

[xml]$xaml = @"
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="Max Setup Wizard" Height="560" Width="680"
        WindowStartupLocation="CenterScreen" ResizeMode="NoResize">
  <Grid Margin="24">
    <Grid.RowDefinitions>
      <RowDefinition Height="*"/>
      <RowDefinition Height="Auto"/>
    </Grid.RowDefinitions>

    <Grid Grid.Row="0">
      <Grid.RowDefinitions>
        <RowDefinition Height="*"/>
        <RowDefinition Height="*"/>
        <RowDefinition Height="*"/>
        <RowDefinition Height="*"/>
        <RowDefinition Height="*"/>
      </Grid.RowDefinitions>

      <StackPanel x:Name="PageWelcome" Grid.Row="0">
        <TextBlock Text="Max Setup Wizard" FontSize="26" FontWeight="Bold" Margin="0,10,0,10"/>
        <TextBlock TextWrapping="Wrap" FontSize="14"
          Text="This wizard will turn this laptop into Max - a private, offline AI best friend who listens for 'Hey Max', talks out loud, sets reminders, cares for the machine, and keeps everything on this laptop.&#x0a;&#x0a;Install location: your user folder ( C:\Users\You\max ).&#x0a;Everything is free and runs locally. No account, no keys, no cloud."/>
      </StackPanel>

      <StackPanel x:Name="PagePrereq" Grid.Row="1" Visibility="Collapsed">
        <TextBlock Text="What this laptop needs" FontSize="20" FontWeight="Bold" Margin="0,10,0,10"/>
        <TextBlock x:Name="TxtPython" TextWrapping="Wrap" Margin="0,4"/>
        <TextBlock x:Name="TxtOllama" TextWrapping="Wrap" Margin="0,4"/>
        <CheckBox x:Name="ChkAllow" Content="Allow winget to install anything listed above as missing (free, official sources)"
                  IsChecked="True" Margin="0,14,0,0" FontSize="13"/>
      </StackPanel>

      <StackPanel x:Name="PageOptions" Grid.Row="2" Visibility="Collapsed">
        <TextBlock Text="How should Max live here?" FontSize="20" FontWeight="Bold" Margin="0,10,0,10"/>
        <CheckBox x:Name="ChkIntegration" IsChecked="True" FontSize="14" Margin="0,6"
          Content="Start with Windows, auto-restart if he crashes, nightly 9pm check-in (recommended)"/>
        <CheckBox x:Name="ChkDesktop" IsChecked="True" FontSize="14" Margin="0,6"
          Content="Desktop shortcut"/>
        <CheckBox x:Name="ChkStartMenu" IsChecked="True" FontSize="14" Margin="0,6"
          Content="Start Menu shortcut"/>
        <TextBlock TextWrapping="Wrap" FontSize="12" Foreground="Gray" Margin="0,14,0,0"
          Text="You can change or remove all of this later from the max folder (uninstall_autostart.bat)."/>
      </StackPanel>

      <StackPanel x:Name="PageInstall" Grid.Row="3" Visibility="Collapsed">
        <TextBlock Text="Installing Max..." FontSize="20" FontWeight="Bold" Margin="0,10,0,10"/>
        <ProgressBar x:Name="BarProgress" Height="22" Minimum="0" Maximum="100"/>
        <TextBlock x:Name="TxtStep" FontWeight="Bold" Margin="0,10,0,4" Text=""/>
        <TextBox x:Name="LstLog" FontFamily="Consolas" FontSize="11" IsReadOnly="True"
                 VerticalScrollBarVisibility="Auto" Height="220" TextWrapping="Wrap"/>
      </StackPanel>

      <StackPanel x:Name="PageFinish" Grid.Row="4" Visibility="Collapsed">
        <TextBlock Text="This laptop is now Max." FontSize="24" FontWeight="Bold" Margin="0,20,0,10"/>
        <TextBlock TextWrapping="Wrap" FontSize="14"
          Text="Say 'Hey Max' any time - he is always listening (locally, only for his name).&#x0a;&#x0a;'Max, mute yourself' - silence him.&#x0a;'Max, shutdown protocol' - stop him completely.&#x0a;stop_max.bat in the max folder - his kill switch."/>
        <CheckBox x:Name="ChkStartNow" IsChecked="True" FontSize="14" Margin="0,16,0,0"
          Content="Wake him up now (a window will open for the first conversation)"/>
      </StackPanel>
    </Grid>

    <StackPanel Grid.Row="1" Orientation="Horizontal" HorizontalAlignment="Right" Margin="0,16,0,0">
      <Button x:Name="BtnBack" Content="Back" Width="110" Height="34" Margin="0,0,10,0" IsEnabled="False"/>
      <Button x:Name="BtnNext" Content="Next" Width="110" Height="34" IsDefault="True"/>
    </StackPanel>
  </Grid>
</Window>
"@

$reader = New-Object System.Xml.XmlNodeReader $xaml
$script:Window = [Windows.Markup.XamlReader]::Load($reader)

function Get-Control([string]$name) { $script:Window.FindName($name) }

$script:PageWelcome = Get-Control "PageWelcome"
$script:PagePrereq  = Get-Control "PagePrereq"
$script:PageOptions = Get-Control "PageOptions"
$script:PageInstall = Get-Control "PageInstall"
$script:PageFinish  = Get-Control "PageFinish"
$script:BtnBack     = Get-Control "BtnBack"
$script:BtnNext     = Get-Control "BtnNext"
$script:TxtPython   = Get-Control "TxtPython"
$script:TxtOllama   = Get-Control "TxtOllama"
$script:BarProgress = Get-Control "BarProgress"
$script:TxtStep     = Get-Control "TxtStep"
$script:LstLog      = Get-Control "LstLog"

$script:PageIndex = 0
$script:Pages = @($script:PageWelcome, $script:PagePrereq, $script:PageOptions, $script:PageInstall, $script:PageFinish)

function Show-Page([int]$index) {
    for ($i = 0; $i -lt $script:Pages.Count; $i++) {
        if ($i -eq $index) { $script:Pages[$i].Visibility = "Visible" }
        else { $script:Pages[$i].Visibility = "Collapsed" }
    }
    $script:BtnBack.IsEnabled = ($index -gt 0 -and $index -lt 3)
    $script:BtnNext.IsEnabled = ($index -lt 3)
    if ($index -eq 3) { $script:BtnNext.Content = "Installing..." } else { $script:BtnNext.Content = "Next" }
}

function Update-UI {
    $script:LstLog.ScrollToEnd()
    $script:Window.Dispatcher.Invoke([action]{}, "Render")
}

function Write-Log([string]$text) {
    $stamp = (Get-Date).ToString("HH:mm:ss")
    $script:LstLog.AppendText("[$stamp] $text`r`n")
    Update-UI
}

function Test-CommandExists([string]$name) {
    return $null -ne (Get-Command $name -ErrorAction SilentlyContinue)
}

function Refresh-Path {
    $machine = [System.Environment]::GetEnvironmentVariable("Path", "Machine")
    $user = [System.Environment]::GetEnvironmentVariable("Path", "User")
    $env:Path = "$machine;$user"
}

function Get-PythonCommand {
    if (Test-CommandExists "python") { return "python" }
    if (Test-CommandExists "py") { return "py -3" }
    return $null
}

function Get-Step([string]$text) {
    $script:TxtStep.Text = $text
    Write-Log $text
}

function Copy-SourceCode {
    $from = $PSScriptRoot
    if ($from -and (Test-Path (Join-Path $from "main.py")) -and ((Resolve-Path $from).Path -ne $script:InstallDir)) {
        Get-Step "Copying Max's code to $script:InstallDir ..."
        robocopy $from $script:InstallDir /E /NFL /NDL /NJH /NJS /XD .venv models logs data knowledge skills exports .git __pycache__ | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "robocopy failed with code $LASTEXITCODE" }
        return
    }
    if (Test-Path (Join-Path $script:InstallDir "main.py")) {
        Write-Log "Max's code is already in place."
        return
    }
    Get-Step "Downloading Max from GitHub..."
    $zip = Join-Path $env:TEMP "max_repo.zip"
    $extract = Join-Path $env:TEMP "max_repo_extract"
    Invoke-WebRequest -Uri $script:RepoZipUrl -OutFile $zip -UseBasicParsing
    if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
    Expand-Archive -Path $zip -DestinationPath $extract -Force
    $inner = Get-ChildItem $extract -Directory | Select-Object -First 1
    New-Item -ItemType Directory -Force -Path $script:InstallDir | Out-Null
    Copy-Item (Join-Path $inner.FullName "*") $script:InstallDir -Recurse -Force
    Remove-Item $zip -Force -ErrorAction SilentlyContinue
}

function Install-Prerequisites {
    $py = Get-PythonCommand
    if ($py) {
        Write-Log "Python already installed."
    } else {
        Get-Step "Installing Python (this can take a few minutes)..."
        & winget install -e --id Python.Python.3.11 --silent --accept-package-agreements --accept-source-agreements | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "winget could not install Python (exit $LASTEXITCODE)" }
        Refresh-Path
        if (-not (Get-PythonCommand)) { throw "Python was installed but needs a reboot to appear. Reboot and run the wizard again." }
    }
    if (Test-CommandExists "ollama") {
        Write-Log "Ollama already installed."
    } else {
        Get-Step "Installing Ollama (Max's brain engine)..."
        & winget install -e --id Ollama.Ollama --silent --accept-package-agreements --accept-source-agreements | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "winget could not install Ollama (exit $LASTEXITCODE)" }
        Refresh-Path
    }
    $env:OLLAMA_KEEP_ALIVE = "2m"
    [System.Environment]::SetEnvironmentVariable("OLLAMA_KEEP_ALIVE", "2m", "User")
}

function New-Venv {
    $venvPython = Join-Path $script:InstallDir ".venv\Scripts\python.exe"
    if (Test-Path $venvPython) { Write-Log "Max's private environment already exists."; return }
    $py = Get-PythonCommand
    Get-Step "Creating Max's private environment..."
    $parts = $py.Split(" ")
    Push-Location $script:InstallDir
    if ($parts.Count -gt 1) { & $parts[0] $parts[1] -m venv .venv } else { & $parts[0] -m venv .venv }
    $code = $LASTEXITCODE
    Pop-Location
    if (-not (Test-Path $venvPython)) { throw "Could not create the Python environment (exit $code)." }
}

function Install-Packages {
    Get-Step "Installing Max's packages (several minutes)..."
    $pip = Join-Path $script:InstallDir ".venv\Scripts\python.exe"
    Push-Location $script:InstallDir
    & $pip -m pip install --upgrade pip --quiet
    & $pip -m pip install -r requirements.txt --quiet
    Pop-Location
    if ($LASTEXITCODE -ne 0) { throw "pip install failed (exit $LASTEXITCODE)" }
}

function Install-Models {
    Get-Step "Growing Max's ears, wake word and voice (biggest download)..."
    $py = Join-Path $script:InstallDir ".venv\Scripts\python.exe"
    Push-Location $script:InstallDir
    & $py download_models.py
    $code = $LASTEXITCODE
    Pop-Location
    if ($code -ne 0) { throw "model download failed (exit $code)" }
}

function Install-Brain {
    Get-Step "Growing Max's brain (Llama 3.2 3B, ~2GB)..."
    if (-not (Test-CommandExists "ollama")) { throw "Ollama is not on PATH yet. Reboot and run the wizard again." }
    Start-Process "ollama" -ArgumentList "serve" -WindowStyle Hidden -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 3
    & ollama pull llama3.2:3b
    if ($LASTEXITCODE -ne 0) { throw "ollama pull failed (exit $LASTEXITCODE)" }
}

function Register-Integration {
    if (-not (Get-Control "ChkIntegration").IsChecked) { return }
    Get-Step "Wiring him into Windows: autostart, watchdog, nightly check..."
    Push-Location $script:InstallDir
    & cmd /c "register_autostart.bat"
    $code = $LASTEXITCODE
    Pop-Location
    if ($code -ne 0) { throw "autostart registration failed (exit $code)" }
}

function New-Shortcuts {
    $ws = New-Object -ComObject WScript.Shell
    $target = "wscript.exe"
    $vbs = Join-Path $script:InstallDir "start_max.vbs"
    if ((Get-Control "ChkDesktop").IsChecked) {
        $lnk = $ws.CreateShortcut((Join-Path ([Environment]::GetFolderPath("Desktop")) "Max.lnk"))
        $lnk.TargetPath = $target
        $lnk.Arguments = "`"$vbs`""
        $lnk.WorkingDirectory = $script:InstallDir
        $lnk.Save()
        Write-Log "Desktop shortcut created."
    }
    if ((Get-Control "ChkStartMenu").IsChecked) {
        $menu = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs"
        $lnk = $ws.CreateShortcut((Join-Path $menu "Max.lnk"))
        $lnk.TargetPath = $target
        $lnk.Arguments = "`"$vbs`""
        $lnk.WorkingDirectory = $script:InstallDir
        $lnk.Save()
        Write-Log "Start Menu shortcut created."
    }
}

$script:InstallSteps = @(
    @{ Label = "Step 1 of 8: Getting Max's code ready"; Action = { Copy-SourceCode } },
    @{ Label = "Step 2 of 8: Checking and installing Python and Ollama"; Action = { Install-Prerequisites } },
    @{ Label = "Step 3 of 8: Creating Max's private environment"; Action = { New-Venv } },
    @{ Label = "Step 4 of 8: Installing Max's packages"; Action = { Install-Packages } },
    @{ Label = "Step 5 of 8: Downloading ears, wake word and voice"; Action = { Install-Models } },
    @{ Label = "Step 6 of 8: Downloading Max's brain"; Action = { Install-Brain } },
    @{ Label = "Step 7 of 8: Integrating with Windows"; Action = { Register-Integration } },
    @{ Label = "Step 8 of 8: Creating shortcuts"; Action = { New-Shortcuts } }
)

function Start-Install {
    $total = $script:InstallSteps.Count
    for ($i = 0; $i -lt $total; $i++) {
        $step = $script:InstallSteps[$i]
        $script:BarProgress.Value = [int](100 * $i / $total)
        & $step.Action
        if ($script:Failed) { return }
    }
    $script:BarProgress.Value = 100
    Write-Log "Injection complete."
    Show-Page 4
    $script:BtnNext.IsEnabled = $false
    $script:BtnBack.IsEnabled = $false
}

# ---- prerequisite page detection ----
if (Get-PythonCommand) { $script:TxtPython.Text = "[OK] Python is installed." ; $script:TxtPython.Foreground = "Green" }
else { $script:TxtPython.Text = "[ ] Python is MISSING - it will be installed for you (free, official)." ; $script:TxtPython.Foreground = "DarkOrange" }
if (Test-CommandExists "ollama") { $script:TxtOllama.Text = "[OK] Ollama is installed." ; $script:TxtOllama.Foreground = "Green" }
else { $script:TxtOllama.Text = "[ ] Ollama is MISSING - it will be installed for you (free, official). It runs Max's brain locally." ; $script:TxtOllama.Foreground = "DarkOrange" }

# ---- navigation ----
$script:BtnNext.Add_Click({
    try {
        if ($script:PageIndex -eq 1) {
            $needsInstall = (-not (Get-PythonCommand)) -or (-not (Test-CommandExists "ollama"))
            if ($needsInstall -and -not (Get-Control "ChkAllow").IsChecked) {
                [System.Windows.MessageBox]::Show("Something is missing and you haven't allowed the install.", "Max Setup") | Out-Null
                return
            }
        }
        if ($script:PageIndex -eq 2) {
            Show-Page 3
            $script:PageIndex = 3
            Start-Install
            return
        }
        if ($script:PageIndex -lt 3) {
            $script:PageIndex = $script:PageIndex + 1
            Show-Page $script:PageIndex
        }
    } catch {
        $script:Failed = $true
        Write-Log "ERROR: $_"
        [System.Windows.MessageBox]::Show("The install hit a problem:`r`n`r`n$_`r`n`r`nSee the log above. You can close this and run the wizard again.", "Max Setup") | Out-Null
    }
})

$script:BtnBack.Add_Click({
    if ($script:PageIndex -gt 0 -and $script:PageIndex -lt 3) {
        $script:PageIndex = $script:PageIndex - 1
        Show-Page $script:PageIndex
    }
})

$script:Window.Add_Closing({
    if ((Get-Control "ChkStartNow").IsChecked -and (Test-Path (Join-Path $script:InstallDir "start_max.bat"))) {
        Start-Process "cmd" -ArgumentList "/c", "`"$script:InstallDir\start_max.bat`""
    }
})

Show-Page 0
$script:Window.ShowDialog() | Out-Null
