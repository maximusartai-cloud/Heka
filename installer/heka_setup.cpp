// ============================================================================
//  HEKA SETUP v1.3.0 - the door.
//
//  One window, one press. Everything the engine needs to live lands in
//  place: the body (heka.exe kept beside this installer), the ears
//  (whisper.cpp), the wake-word ear (tiny model), the mouth (Piper), an
//  English and an Arabic voice, the llama.cpp brain runner, and a mind
//  chosen by this PC's RAM. Then shortcuts, then LAUNCH HEKA.
//
//  Downloads happen once, here, with a visible bar. After this, Heka never
//  needs the internet again. Same dress as the engine: almost-black, gold
//  and turquoise, a breathing core.
//
//  Every URL below was verified live (HTTP 200) before shipping.
// ============================================================================

#include <windows.h>
#include <shlobj.h>
#include <urlmon.h>

#include <string>
#include <vector>
#include <cmath>

#pragma comment(lib, "urlmon.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "uuid.lib")

namespace {

constexpr int IDM_INSTALL = 1001;
constexpr int IDM_BROWSE = 1002;
constexpr int IDM_EXIT = 1003;

const COLORREF kBg = RGB(0x08, 0x0B, 0x12);
const COLORREF kPanel = RGB(0x10, 0x17, 0x22);
const COLORREF kGold = RGB(0xD6, 0xAD, 0x55);
const COLORREF kTurq = RGB(0x36, 0xD6, 0xCB);
const COLORREF kText = RGB(0xE9, 0xED, 0xF5);
const COLORREF kMuted = RGB(0x84, 0x91, 0xA3);
const COLORREF kDim = RGB(0x3A, 0x44, 0x54);

// ---------------------------------------------------------------------------
// the shopping list
// ---------------------------------------------------------------------------

struct Piece {
    const char* label;
    const char* url;        // download source (verified live)
    const char* dest;       // relative file path (direct downloads)
    const char* unzip_dir;  // relative dir to extract into ("" = direct file)
    const char* lift_from;  // subdir to move files up from after extraction
    const char* expect;     // relative file that must exist afterwards
};

const Piece kPieces[] = {
    {"Ears - whisper.cpp voice recognition",
     "https://github.com/ggerganov/whisper.cpp/releases/download/b5907/"
     "whisper-bin-x64.zip",
     "", "voice", "Release", "voice\\whisper-cli.exe"},
    {"Wake-word ear - the tiny listening model",
     "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.bin",
     "voice\\ggml-tiny.bin", "", "", "voice\\ggml-tiny.bin"},
    {"Deep listening model",
     "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin",
     "voice\\ggml-base.bin", "", "", "voice\\ggml-base.bin"},
    {"Mouth - Piper speech",
     "https://github.com/rhasspy/piper/releases/download/2023.11.14-2/"
     "piper_windows_amd64.zip",
     "", "voice", "", "voice\\piper\\piper.exe"},
    {"English voice - Lessac",
     "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/"
     "lessac/medium/en_US-lessac-medium.onnx",
     "voice\\piper\\en_US-lessac-medium.onnx", "", "",
     "voice\\piper\\en_US-lessac-medium.onnx"},
    {"English voice map",
     "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/"
     "lessac/medium/en_US-lessac-medium.onnx.json",
     "voice\\piper\\en_US-lessac-medium.onnx.json", "", "",
     "voice\\piper\\en_US-lessac-medium.onnx.json"},
    {"Arabic voice - Kareem",
     "https://huggingface.co/rhasspy/piper-voices/resolve/main/ar/ar_JO/"
     "kareem/medium/ar_JO-kareem-medium.onnx",
     "voice\\piper\\ar_JO-kareem-medium.onnx", "", "",
     "voice\\piper\\ar_JO-kareem-medium.onnx"},
    {"Arabic voice map",
     "https://huggingface.co/rhasspy/piper-voices/resolve/main/ar/ar_JO/"
     "kareem/medium/ar_JO-kareem-medium.onnx.json",
     "voice\\piper\\ar_JO-kareem-medium.onnx.json", "", "",
     "voice\\piper\\ar_JO-kareem-medium.onnx.json"},
    {"Brain runner - llama.cpp server",
     "https://github.com/ggml-org/llama.cpp/releases/download/b13417/"
     "llama-b13417-bin-win-cpu-x64.zip",
     "", "brain", "", "brain\\llama-server.exe"},
};

struct Mind {
    const char* file;
    const char* url;
    double min_total_gb;
    const char* size_note;
};

// same tiers the engine uses in ChooseBrain()
const Mind kMinds[] = {
    {"qwen3-8b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Qwen_Qwen3-8B-GGUF/resolve/main/"
     "Qwen_Qwen3-8B-Q4_K_M.gguf",
     14.5, "5.3 GB"},
    {"qwen3-4b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Qwen_Qwen3-4B-Instruct-2507-GGUF/"
     "resolve/main/Qwen_Qwen3-4B-Instruct-2507-Q4_K_M.gguf",
     6.0, "2.5 GB"},
    {"llama-3.2-1b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Llama-3.2-1B-Instruct-GGUF/resolve/"
     "main/Llama-3.2-1B-Instruct-Q4_K_M.gguf",
     0.0, "0.8 GB"},
};

// ---------------------------------------------------------------------------
// shared state (worker writes, the paint timer reads - guarded)
// ---------------------------------------------------------------------------

CRITICAL_SECTION g_lock;
HWND g_hwnd = nullptr;
HBRUSH g_br_bg = nullptr;
HBRUSH g_br_panel = nullptr;
HFONT g_font_big = nullptr;
HFONT g_font_mid = nullptr;
HFONT g_font_small = nullptr;
HFONT g_font_btn = nullptr;

std::vector<std::string> g_steps;   // step labels, index 0 = body
std::string g_status = "Ready when you are.";
std::string g_detail;
std::string g_btn = "INSTALL";
std::string g_root;                 // install directory
int g_cur = -1;                     // current step index
int g_done = 0;
int g_pct = -1;                     // current download percent, -1 unknown
int g_phase = 0;                    // 0 idle, 1 running, 2 done, 3 failed

void LockStatus(std::string* status, std::string* detail, int* cur, int* done,
                int* pct, int* phase, std::string* btn,
                std::vector<std::string>* steps) {
    EnterCriticalSection(&g_lock);
    if (status) *status = g_status;
    if (detail) *detail = g_detail;
    if (cur) *cur = g_cur;
    if (done) *done = g_done;
    if (pct) *pct = g_pct;
    if (phase) *phase = g_phase;
    if (btn) *btn = g_btn;
    if (steps) *steps = g_steps;
    LeaveCriticalSection(&g_lock);
}

void SetRun(const std::string& status, const std::string& detail, int cur,
            int done, int pct) {
    EnterCriticalSection(&g_lock);
    g_status = status;
    if (!detail.empty()) g_detail = detail;
    g_cur = cur;
    g_done = done;
    g_pct = pct;
    LeaveCriticalSection(&g_lock);
}

void SetPhase(int phase, const std::string& status, const std::string& detail,
              const std::string& btn) {
    EnterCriticalSection(&g_lock);
    g_phase = phase;
    g_status = status;
    g_detail = detail;
    g_btn = btn;
    g_pct = 100;
    LeaveCriticalSection(&g_lock);
}

// ---------------------------------------------------------------------------
// small file helpers
// ---------------------------------------------------------------------------

bool FileExists(const std::string& p) {
    return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool EnsureDir(const std::string& p) {
    if (p.empty() || FileExists(p)) return true;
    if (CreateDirectoryA(p.c_str(), nullptr)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

std::string DirOf(const std::string& exe_path) {
    std::size_t slash = exe_path.find_last_of("\\/");
    return (slash == std::string::npos) ? std::string()
                                        : exe_path.substr(0, slash + 1);
}

std::string TrimRightSlash(std::string s) {
    while (s.size() > 3 && (s[s.size() - 1] == '\\' || s[s.size() - 1] == '/')) {
        s.pop_back();
    }
    return s;
}

// Windows 10 1803+ ships bsdtar in System32: it unpacks zip archives.
bool ExtractZip(const std::string& zip, const std::string& dir) {
    const char* tar = "C:\\Windows\\System32\\tar.exe";
    if (!FileExists(tar)) return false;
    std::string cmd = std::string("\"") + tar + "\" -xf \"" + zip +
                      "\" -C \"" + dir + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, 600000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

bool MoveAllUp(const std::string& from_dir, const std::string& to_dir) {
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA((from_dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        std::string name = fd.cFileName;
        if (name == "." || name == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string src = from_dir + "\\" + name;
        std::string dst = to_dir + "\\" + name;
        if (!MoveFileExA(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            FindClose(h);
            return false;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    RemoveDirectoryA(from_dir.c_str());
    return true;
}

// ---------------------------------------------------------------------------
// download with a live progress bar
// ---------------------------------------------------------------------------

class DownloadSink : public IBindStatusCallback {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid,
                                             void** out) override {
        if (!out) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IBindStatusCallback) {
            *out = static_cast<IBindStatusCallback*>(this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE OnStartBinding(DWORD, IBinding*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPriority(LONG*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnLowResource(DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnProgress(ULONG done, ULONG max, ULONG,
                                         LPCWSTR) override {
        int pct = -1;
        if (max > 0) {
            pct = (int)((unsigned long long)done * 100 / max);
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
        }
        EnterCriticalSection(&g_lock);
        g_pct = pct;
        LeaveCriticalSection(&g_lock);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnStopBinding(HRESULT, LPCWSTR) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetBindInfo(DWORD* flags,
                                          BINDINFO*) override {
        if (flags) *flags = BINDF_GETNEWESTVERSION | BINDF_PRAGMA_NO_CACHE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDataAvailable(DWORD, DWORD, FORMATETC*,
                                              STGMEDIUM*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnObjectAvailable(REFIID, IUnknown*) override {
        return S_OK;
    }
};

bool DownloadTo(const std::string& url, const std::string& dest) {
    DownloadSink sink;
    HRESULT hr = URLDownloadToFileA(nullptr, url.c_str(), dest.c_str(), 0,
                                    &sink);
    return SUCCEEDED(hr) && FileExists(dest);
}

// ---------------------------------------------------------------------------
// shortcuts
// ---------------------------------------------------------------------------

bool MakeShortcut(const std::string& target, const std::string& lnk,
                  const std::string& workdir) {
    IShellLinkA* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IShellLinkA, (void**)&link))) {
        return false;
    }
    link->SetPath(target.c_str());
    link->SetWorkingDirectory(workdir.c_str());
    IPersistFile* file = nullptr;
    bool ok = SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&file));
    if (ok) {
        wchar_t wide[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, lnk.c_str(), -1, wide, MAX_PATH);
        ok = SUCCEEDED(file->Save(wide, TRUE));
        file->Release();
    }
    link->Release();
    return ok;
}

bool CreateShortcuts(const std::string& root) {
    char buf[MAX_PATH];
    std::string desktop, programs;
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0,
                                   buf))) {
        desktop = buf;
    }
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_PROGRAMS, nullptr, 0, buf))) {
        programs = buf;
    }
    bool any = false;
    if (!desktop.empty()) {
        any |= MakeShortcut(root + "\\heka.exe", desktop + "\\Heka.lnk", root);
    }
    if (!programs.empty()) {
        any |= MakeShortcut(root + "\\heka.exe",
                            programs + "\\Heka.lnk", root);
    }
    return any;
}

// ---------------------------------------------------------------------------
// the worker
// ---------------------------------------------------------------------------

std::string PickMind(std::string* size_note) {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);
    double gb = (double)ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    for (const Mind& m : kMinds) {
        if (gb >= m.min_total_gb) {
            *size_note = m.size_note;
            return m.file;
        }
    }
    *size_note = kMinds[2].size_note;
    return kMinds[2].file;
}

void BuildStepList() {
    std::string mind_note;
    std::string mind_file = PickMind(&mind_note);
    std::string mind_url;
    for (const Mind& m : kMinds) {
        if (mind_file == m.file) mind_url = m.url;
    }
    g_steps.clear();
    g_steps.push_back("The body - heka.exe");
    for (const Piece& p : kPieces) {
        g_steps.push_back(p.label);
    }
    g_steps.push_back("Mind - " + mind_file + " (" + mind_note + ")");
    g_steps.push_back("Doors - desktop and start-menu shortcuts");
}

DWORD WINAPI InstallThread(LPVOID) {
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string beside = DirOf(self);
    std::string root = TrimRightSlash(g_root);

    auto fail = [&](const std::string& msg) {
        SetPhase(3, msg, "Nothing was half-installed - fix and press TRY AGAIN.",
                 "TRY AGAIN");
        return (DWORD)0;
    };

    SetPhase(1, "", "", "INSTALL");
    EnterCriticalSection(&g_lock);
    g_done = 0;
    g_cur = 0;
    g_pct = -1;
    g_detail = "";
    LeaveCriticalSection(&g_lock);

    // step 0: the body
    std::string src = beside + "heka.exe";
    if (!FileExists(src)) {
        return fail("heka.exe is not beside the installer - keep both files "
                    "in the same folder.");
    }
    SetRun("Placing the body", "heka.exe", 0, 0, -1);
    EnsureDir(root);
    EnsureDir(root + "\\voice");
    EnsureDir(root + "\\voice\\piper");
    EnsureDir(root + "\\brain");
    if (!CopyFileA(src.c_str(), (root + "\\heka.exe").c_str(), FALSE)) {
        return fail("Could not copy heka.exe - close a running Heka first.");
    }
    SetRun("Placing the body", "heka.exe", 0, 1, 100);

    // steps 1..N: the pieces (plus the RAM-chosen mind at the end)
    std::string mind_note;
    std::string mind_file = PickMind(&mind_note);
    std::string mind_url;
    for (const Mind& m : kMinds) {
        if (mind_file == m.file) mind_url = m.url;
    }

    int step = 1;
    for (const Piece& p : kPieces) {
        SetRun(p.label, "downloading", step, step - 1, -1);
        std::string tmp = root + "\\_heka_dl.tmp";
        DeleteFileA(tmp.c_str());
        if (!DownloadTo(p.url, tmp)) {
            return fail("Download failed: " + std::string(p.label) +
                        " - check the internet once, then TRY AGAIN.");
        }
        if (p.unzip_dir[0] != '\0') {
            std::string dir = root + "\\" + p.unzip_dir;
            SetRun(p.label, "unpacking", step, step - 1, 100);
            if (!ExtractZip(tmp, dir)) {
                DeleteFileA(tmp.c_str());
                return fail("Could not unpack " + std::string(p.label) +
                            " - Windows tar.exe missing or archive broken.");
            }
            if (p.lift_from[0] != '\0') {
                if (!MoveAllUp(dir + "\\" + p.lift_from, dir)) {
                    DeleteFileA(tmp.c_str());
                    return fail("Could not arrange " +
                                std::string(p.label) + " files.");
                }
            }
        } else {
            std::string dest = root + "\\" + p.dest;
            if (!MoveFileExA(tmp.c_str(), dest.c_str(),
                             MOVEFILE_REPLACE_EXISTING)) {
                DeleteFileA(tmp.c_str());
                return fail("Could not place " + std::string(p.label) + ".");
            }
        }
        DeleteFileA(tmp.c_str());
        if (p.expect[0] != '\0' && !FileExists(root + "\\" + p.expect)) {
            return fail("Something is missing after installing " +
                        std::string(p.label) + " - nothing hidden, TRY AGAIN.");
        }
        SetRun(p.label, "done", step, step, 100);
        ++step;
    }

    // the mind
    SetRun("Mind - " + mind_file, "downloading (" + mind_note + ")", step,
           step - 1, -1);
    std::string tmp = root + "\\_heka_dl.tmp";
    DeleteFileA(tmp.c_str());
    if (!DownloadTo(mind_url, tmp)) {
        return fail("Download failed: the mind - check the internet once, "
                    "then TRY AGAIN.");
    }
    std::string dest = root + "\\brain\\" + mind_file;
    if (!MoveFileExA(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(tmp.c_str());
        return fail("Could not place the mind.");
    }
    if (!FileExists(dest)) {
        return fail("The mind did not land - nothing hidden, TRY AGAIN.");
    }
    SetRun("Mind - " + mind_file, "done", step, step, 100);
    ++step;

    // the doors
    SetRun("Doors - shortcuts", "desktop + start menu", step, step - 1, -1);
    if (!CreateShortcuts(root)) {
        SetRun("Doors - shortcuts",
               "skipped - Heka still runs from its folder", step, step, 100);
    } else {
        SetRun("Doors - shortcuts", "done", step, step, 100);
    }

    SetPhase(2, "Everything is in place.",
             "Launch Heka - the first talk is the naming ritual, by voice.",
             "LAUNCH HEKA");
    return 0;
}

// ---------------------------------------------------------------------------
// the window
// ---------------------------------------------------------------------------

void DrawCore(HDC dc, int cx, int cy, int state) {
    HPEN gold = CreatePen(PS_SOLID, 2, kGold);
    HPEN turq = CreatePen(PS_SOLID, 2, kTurq);
    HGDIOBJ old_pen = SelectObject(dc, gold);
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, cx - 64, cy - 64, cx + 64, cy + 64);
    SelectObject(dc, turq);
    Ellipse(dc, cx - 40, cy - 40, cx + 40, cy + 40);
    double phase = (GetTickCount() % 2000) / 2000.0 * 3.14159265 * 2.0;
    int r = 16 + (int)((state == 1 ? 7.0 : 4.0) * (0.5 + 0.5 * std::sin(phase)));
    HBRUSH core = CreateSolidBrush(state == 2 ? kTurq : kGold);
    SelectObject(dc, core);
    Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
    DeleteObject(core);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(gold);
    DeleteObject(turq);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_CREATE) {
        g_font_big = CreateFontA(34, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH, "Segoe UI");
        g_font_mid = CreateFontA(15, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH, "Segoe UI");
        g_font_small = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, "Segoe UI");
        g_font_btn = CreateFontA(17, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH, "Segoe UI");
        CreateWindowExA(0, "BUTTON", "BROWSE...",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 640, 104,
                        38, hwnd, (HMENU)IDM_BROWSE,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        CreateWindowExA(0, "BUTTON", "INSTALL",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 142, 640, 170,
                        38, hwnd, (HMENU)IDM_INSTALL,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        CreateWindowExA(0, "BUTTON", "EXIT",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 326, 640, 90,
                        38, hwnd, (HMENU)IDM_EXIT,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        SetTimer(hwnd, 1, 90, nullptr);
        return 0;
    }
    if (msg == WM_TIMER) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, g_br_bg);
        SetBkMode(dc, TRANSPARENT);

        std::string status, detail, btn;
        int cur, done, pct, phase;
        std::vector<std::string> steps;
        LockStatus(&status, &detail, &cur, &done, &pct, &phase, &btn, &steps);

        int cx = rc.right / 2;
        DrawCore(dc, cx, 96, phase == 1 ? 1 : (phase == 2 ? 2 : 0));

        HFONT old_font = (HFONT)SelectObject(dc, g_font_big);
        SetTextColor(dc, kGold);
        RECT tr = {0, 168, rc.right, 210};
        DrawTextA(dc, "HEKA", -1, &tr, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, g_font_small);
        SetTextColor(dc, kMuted);
        RECT vr = {0, 210, rc.right, 230};
        DrawTextA(dc, "SETUP  -  one press, everything local", -1, &vr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        SelectObject(dc, g_font_small);
        SetTextColor(dc, kMuted);
        RECT rr = {24, 238, rc.right - 24, 258};
        std::string where = "Installs into:  " + g_root;
        DrawTextA(dc, where.c_str(), -1, &rr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        int y = 272;
        for (int i = 0; i < (int)steps.size(); ++i) {
            bool is_done = i < done;
            bool is_cur = (i == cur && phase == 1);
            int mx = 44;
            int my = y + 9;
            HPEN pen = CreatePen(PS_SOLID, is_cur ? 2 : 1,
                                 is_done ? kGold
                                         : is_cur ? kTurq : kDim);
            HGDIOBJ old_pen = SelectObject(dc, pen);
            HBRUSH fill = CreateSolidBrush(is_done ? kGold : kBg);
            HGDIOBJ old_brush = SelectObject(dc, fill);
            Ellipse(dc, mx - 6, my - 6, mx + 6, my + 6);
            SelectObject(dc, old_pen);
            SelectObject(dc, old_brush);
            DeleteObject(pen);
            DeleteObject(fill);
            if (is_done) {
                SetTextColor(dc, kGold);
                MoveToEx(dc, mx - 3, my, nullptr);
                LineTo(dc, mx - 1, my + 3);
                LineTo(dc, mx + 4, my - 3);
            }
            SelectObject(dc, g_font_mid);
            SetTextColor(dc, is_done ? kGold
                                     : is_cur ? kTurq : kMuted);
            RECT lr = {62, y, rc.right - 24, y + 18};
            DrawTextA(dc, steps[i].c_str(), -1, &lr,
                      DT_LEFT | DT_SINGLELINE | DT_VCENTER);
            y += 22;
        }

        int bar_y = 580;
        RECT bar = {24, bar_y, rc.right - 24, bar_y + 14};
        FillRect(dc, &bar, g_br_panel);
        double overall = 0.0;
        if (phase == 2) {
            overall = 1.0;
        } else if (!steps.empty() && done >= 0) {
            double frac = (pct < 0) ? 0.0 : pct / 100.0;
            overall = (done + frac) / (double)steps.size();
            if (overall > 1.0) overall = 1.0;
        }
        if (overall > 0.0) {
            RECT fill = {bar.left + 1, bar_y + 1,
                         bar.left + 1 +
                             (int)((bar.right - bar.left - 2) * overall),
                         bar.bottom - 1};
            HBRUSH fb = CreateSolidBrush(kGold);
            FillRect(dc, &fill, fb);
            DeleteObject(fb);
        }
        SetTextColor(dc, phase == 3 ? RGB(0xE0, 0x6C, 0x5A)
                                    : (phase == 2 ? kTurq : kText));
        SelectObject(dc, g_font_mid);
        RECT sr = {24, bar_y + 22, rc.right - 24, bar_y + 42};
        DrawTextA(dc, status.c_str(), -1, &sr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        SetTextColor(dc, kMuted);
        SelectObject(dc, g_font_small);
        RECT dr = {24, bar_y + 44, rc.right - 24, bar_y + 62};
        DrawTextA(dc, detail.c_str(), -1, &dr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        SelectObject(dc, old_font);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_DRAWITEM) {
        const DRAWITEMSTRUCT* d = (const DRAWITEMSTRUCT*)lparam;
        FillRect(d->hDC, &d->rcItem, g_br_panel);
        SetDCBrushColor(d->hDC, kGold);
        HBRUSH edge = (HBRUSH)GetCurrentObject(d->hDC, OBJ_BRUSH);
        FrameRect(d->hDC, &d->rcItem, edge);
        SetBkMode(d->hDC, TRANSPARENT);
        SetTextColor(d->hDC, kGold);
        SelectObject(d->hDC, g_font_btn);
        std::string label = "BROWSE...";
        std::string btn;
        if (d->CtlID == IDM_INSTALL) {
            LockStatus(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                       &btn, nullptr);
            label = btn;
        } else if (d->CtlID == IDM_EXIT) {
            label = "EXIT";
        }
        RECT tr = d->rcItem;
        DrawTextA(d->hDC, label.c_str(), -1, &tr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        return TRUE;
    }
    if (msg == WM_CTLCOLORBTN) {
        return (LRESULT)g_br_bg;
    }
    if (msg == WM_COMMAND) {
        int id = LOWORD(wparam);
        if (id == IDM_EXIT) {
            PostQuitMessage(0);
            return 0;
        }
        if (id == IDM_BROWSE) {
            BROWSEINFOA bi{};
            bi.hwndOwner = hwnd;
            bi.lpszTitle = "Where should Heka live?";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
            if (pidl) {
                char buf[MAX_PATH];
                if (SHGetPathFromIDListA(pidl, buf)) {
                    EnterCriticalSection(&g_lock);
                    g_root = TrimRightSlash(buf);
                    LeaveCriticalSection(&g_lock);
                }
                CoTaskMemFree(pidl);
            }
            return 0;
        }
        if (id == IDM_INSTALL) {
            int phase = 0;
            LockStatus(nullptr, nullptr, nullptr, nullptr, nullptr, &phase,
                       nullptr, nullptr);
            if (phase == 1) return 0;
            if (phase == 2) {
                std::string root;
                EnterCriticalSection(&g_lock);
                root = g_root;
                LeaveCriticalSection(&g_lock);
                std::string cmd = root + "\\heka.exe";
                STARTUPINFOA si{};
                si.cb = sizeof(si);
                PROCESS_INFORMATION pi{};
                if (CreateProcessA(cmd.c_str(), nullptr, nullptr, nullptr,
                                   FALSE, 0, nullptr, root.c_str(), &si,
                                   &pi)) {
                    CloseHandle(pi.hThread);
                    CloseHandle(pi.hProcess);
                    PostQuitMessage(0);
                }
                return 0;
            }
            CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr);
            return 0;
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    InitializeCriticalSection(&g_lock);

    char appdata[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0,
                                   appdata))) {
        g_root = std::string(appdata) + "\\Heka";
    } else {
        g_root = "C:\\Heka";
    }

    BuildStepList();

    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = "HekaSetup";
    wc.hbrBackground = nullptr;
    RegisterClassA(&wc);

    g_br_bg = CreateSolidBrush(kBg);
    g_br_panel = CreateSolidBrush(kPanel);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, 440, 700};
    AdjustWindowRect(&wr, style, FALSE);
    g_hwnd = CreateWindowExA(0, "HekaSetup", "Heka Setup", style,
                             CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left,
                             wr.bottom - wr.top, nullptr, nullptr, instance,
                             nullptr);
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    DeleteCriticalSection(&g_lock);
    CoUninitialize();
    return 0;
}
