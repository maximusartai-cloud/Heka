# Max

A one-shot Windows installer for **Max**, a fully local AI assistant.

- 100% local — no API keys, no accounts, no internet needed after install
- Runs the [llama.cpp](https://github.com/ggml-org/llama.cpp) engine with the Llama 3.2 3B Instruct model

## Install

1. Save `max-installer.ps1` anywhere.
2. Open PowerShell and run:

   ```
   powershell -ExecutionPolicy Bypass -File "<path-to>\max-installer.ps1"
   ```

3. When it prints `DONE`, open `C:\Max` and double-click **Start Max.bat**.
   A browser tab opens Max's chat at `http://127.0.0.1:8080`.

The installer is resumable: rerun it any time and already-downloaded files are skipped.
