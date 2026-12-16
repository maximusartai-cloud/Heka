# Max

A one-shot Windows installer for **Max**, a fully local AI assistant.

- 100% local — no API keys, no accounts, no internet needed after install
- Runs the [llama.cpp](https://github.com/ggml-org/llama.cpp) engine with the Llama 3.2 3B Instruct model
- Installs everything into `C:\Max`

## Install

1. Save `max-installer.ps1` anywhere.
2. Open PowerShell and run:

   ```
   powershell -ExecutionPolicy Bypass -File "<path-to>\max-installer.ps1"
   ```

3. When it prints `DONE`, open `C:\Max`:
   - **Start Max.bat** — chat with Max in a console window (no browser)
   - **Start Max Web UI.bat** — same brain in a browser window. Note: it opens
     `http://127.0.0.1:8080`, which is your own machine — it works with Wi-Fi off.

Both launchers can be used at the same time or either alone. The installer is
resumable: rerun it any time and already-downloaded files are skipped.
