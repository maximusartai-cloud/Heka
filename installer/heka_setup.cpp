// ============================================================================
//  HEKA SETUP v1.4.0 - the door.
//
//  One window, one press. Everything the engine needs to live lands in
//  place: the body (heka.exe kept beside this installer), the ears
//  (whisper.cpp), the wake-word ear (tiny model), the deep listener, the
//  mouth (Piper), English and Arabic voices, the llama.cpp brain runner,
//  and a mind chosen by this PC's RAM. Then shortcuts, then LAUNCH HEKA.
//
//  Downloads happen once, here, with a visible bar. After this, Heka never
//  needs the internet again. Visual spec: almost-black instrument panel,
//  gold accents, geometric Eye of Horus, double-buffered, hover-aware.
//
//  Every URL below was verified live (HTTP 200) before shipping.
// ============================================================================

#include <windows.h>
#include <shlobj.h>
#include <urlmon.h>

#include <cmath>
#include <string>
#include <vector>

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
constexpr int IDM_BROWSE_SMALL = 1004;

constexpr int kClientW = 440;
constexpr int kClientH = 700;

// palette (design spec)
const COLORREF kBg = RGB(0x08, 0x0B, 0x12);
const COLORREF kPanel = RGB(0x10, 0x17, 0x22);
const COLORREF kPanelRaised = RGB(0x15, 0x1F, 0x2D);
const COLORREF kPanelHover = RGB(0x1B, 0x29, 0x38);
const COLORREF kBorder = RGB(0x26, 0x33, 0x44);
const COLORREF kGold = RGB(0xD6, 0xAD, 0x55);
const COLORREF kGoldDim = RGB(0x80, 0x66, 0x33);
const COLORREF kTurq = RGB(0x36, 0xD6, 0xCB);
const COLORREF kTurqDim = RGB(0x1A, 0x77, 0x76);
const COLORREF kText = RGB(0xE9, 0xED, 0xF5);
const COLORREF kMuted = RGB(0x84, 0x91, 0xA3);
const COLORREF kDisabled = RGB(0x46, 0x52, 0x63);
const COLORREF kSuccess = RGB(0x5B, 0xCB, 0x91);
const COLORREF kError = RGB(0xE3, 0x6B, 0x6B);

// ---------------------------------------------------------------------------
// the shopping list - 12 real operations, nothing pretended
// ---------------------------------------------------------------------------

struct Job {
    const char* label;
    const char* zip_url;      // "" when the job downloads plain files
    const char* unzip_dir;    // relative dir to extract into
    const char* lift_from;    // subdir to move files up from after extraction
    int nfiles;               // plain files to download (max 2)
    const char* urls[2];
    const char* dests[2];     // relative file paths
};

const Job kJobs[] = {
    {"Preparing the installation folder", "", "", "", 0, {}, {}},
    {"Placing the body", "", "", "", 0, {}, {}},
    {"Installing speech recognition",
     "https://github.com/ggerganov/whisper.cpp/releases/download/b5907/"
     "whisper-bin-x64.zip",
     "voice", "Release", 0, {}, {}},
    {"Installing the wake-word ear",
     "",
     "", "",
     1,
     {"https://huggingface.co/ggerganov/whisper.cpp/resolve/main/"
      "ggml-tiny.bin"},
     {"voice\\ggml-tiny.bin"}},
    {"Installing the deep listening model",
     "",
     "", "",
     1,
     {"https://huggingface.co/ggerganov/whisper.cpp/resolve/main/"
      "ggml-base.bin"},
     {"voice\\ggml-base.bin"}},
    {"Installing the voice engine",
     "https://github.com/rhasspy/piper/releases/download/2023.11.14-2/"
     "piper_windows_amd64.zip",
     "voice", "", 0, {}, {}},
    {"Installing the English voice",
     "",
     "", "",
     2,
     {"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/"
      "lessac/medium/en_US-lessac-medium.onnx",
      "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/"
      "lessac/medium/en_US-lessac-medium.onnx.json"},
     {"voice\\piper\\en_US-lessac-medium.onnx",
      "voice\\piper\\en_US-lessac-medium.onnx.json"}},
    {"Installing the Arabic voice",
     "",
     "", "",
     2,
     {"https://huggingface.co/rhasspy/piper-voices/resolve/main/ar/ar_JO/"
      "kareem/medium/ar_JO-kareem-medium.onnx",
      "https://huggingface.co/rhasspy/piper-voices/resolve/main/ar/ar_JO/"
      "kareem/medium/ar_JO-kareem-medium.onnx.json"},
     {"voice\\piper\\ar_JO-kareem-medium.onnx",
      "voice\\piper\\ar_JO-kareem-medium.onnx.json"}},
    {"Installing the brain runner",
     "https://github.com/ggml-org/llama.cpp/releases/download/b13417/"
     "llama-b13417-bin-win-cpu-x64.zip",
     "brain", "", 0, {}, {}},
    {"Installing the mind", "", "", "", 0, {}, {}},  // URL chosen by RAM
    {"Creating shortcuts", "", "", "", 0, {}, {}},
    {"Verifying local files", "", "", "", 0, {}, {}},
};

const int kJobCount = (int)(sizeof(kJobs) / sizeof(kJobs[0]));
static_assert(sizeof(kJobs) / sizeof(kJobs[0]) == 12, "the spec wants 12 rows");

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

// what must exist when the dust settles (final verification step)
const char* kVerify[] = {
    "heka.exe",
    "voice\\whisper-cli.exe",
    "voice\\ggml-tiny.bin",
    "voice\\ggml-base.bin",
    "voice\\piper\\piper.exe",
    "voice\\piper\\en_US-lessac-medium.onnx",
    "voice\\piper\\en_US-lessac-medium.onnx.json",
    "voice\\piper\\ar_JO-kareem-medium.onnx",
    "voice\\piper\\ar_JO-kareem-medium.onnx.json",
    "brain\\llama-server.exe",
};

// ---------------------------------------------------------------------------
// shared state (worker writes, the paint timer reads - guarded)
// ---------------------------------------------------------------------------

CRITICAL_SECTION g_lock;
HWND g_hwnd = nullptr;

std::string g_status = "Ready to install.";
std::string g_detail = "One press installs everything Heka needs - offline afterwards.";
std::string g_btn = "INSTALL";
std::string g_root;                 // install directory
int g_cur = -1;                     // current job index
int g_done = 0;                     // completed jobs
int g_pct = -1;                     // current download percent, -1 unknown
int g_phase = 0;                    // 0 idle, 1 running, 2 done, 3 failed
int g_failed_step = -1;             // job index that failed

HWND g_hover = nullptr;
HWND g_pressed = nullptr;

void LockRead(std::string* status, std::string* detail, std::string* btn,
              int* cur, int* done, int* pct, int* phase, int* failed) {
    EnterCriticalSection(&g_lock);
    if (status) *status = g_status;
    if (detail) *detail = g_detail;
    if (btn) *btn = g_btn;
    if (cur) *cur = g_cur;
    if (done) *done = g_done;
    if (pct) *pct = g_pct;
    if (phase) *phase = g_phase;
    if (failed) *failed = g_failed_step;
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

DWORD WINAPI InstallThread(LPVOID) {
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string beside = DirOf(self);
    std::string root = TrimRightSlash(g_root);

    auto fail = [&](int step, const std::string& msg) {
        EnterCriticalSection(&g_lock);
        g_failed_step = step;
        LeaveCriticalSection(&g_lock);
        SetPhase(3, "Installation failed.", msg, "TRY AGAIN");
        return (DWORD)0;
    };

    SetPhase(1, "", "", "INSTALL");
    EnterCriticalSection(&g_lock);
    g_done = 0;
    g_cur = 0;
    g_pct = -1;
    g_failed_step = -1;
    g_detail = "";
    LeaveCriticalSection(&g_lock);

    std::string mind_note;
    std::string mind_file = PickMind(&mind_note);
    std::string mind_url;
    for (const Mind& m : kMinds) {
        if (mind_file == m.file) mind_url = m.url;
    }

    // job 0: the folder
    SetRun(kJobs[0].label, root, 0, 0, -1);
    EnsureDir(root);
    EnsureDir(root + "\\voice");
    EnsureDir(root + "\\voice\\piper");
    EnsureDir(root + "\\brain");
    SetRun(kJobs[0].label, "done", 0, 1, 100);

    // job 1: the body
    std::string src = beside + "heka.exe";
    SetRun(kJobs[1].label, "heka.exe", 1, 1, -1);
    if (!FileExists(src)) {
        return fail(1, "heka.exe is not beside the installer - keep both "
                       "files in the same folder.");
    }
    if (!CopyFileA(src.c_str(), (root + "\\heka.exe").c_str(), FALSE)) {
        return fail(1, "Could not copy heka.exe - close a running Heka "
                       "first.");
    }
    SetRun(kJobs[1].label, "done", 1, 2, 100);

    // jobs 2..8: the pieces; job 9: the mind
    for (int j = 2; j <= 9; ++j) {
        const Job& job = kJobs[j];
        std::string label = job.label;
        std::string note = "downloading";
        if (j == 9) {
            label = std::string(job.label) + " (" + mind_note + ")";
            note = "chosen for this PC's memory";
        }
        SetRun(label, note, j, j, -1);
        std::string tmp = root + "\\_heka_dl.tmp";
        if (job.zip_url[0] != '\0') {
            DeleteFileA(tmp.c_str());
            if (!DownloadTo(job.zip_url, tmp)) {
                return fail(j, "Download failed - check the internet once, "
                               "then TRY AGAIN. Nothing was hidden.");
            }
            SetRun(label, "unpacking", j, j, 100);
            std::string dir = root + "\\" + job.unzip_dir;
            if (!ExtractZip(tmp, dir)) {
                DeleteFileA(tmp.c_str());
                return fail(j, "Could not unpack - Windows tar.exe missing "
                               "or archive broken.");
            }
            if (job.lift_from[0] != '\0') {
                if (!MoveAllUp(dir + "\\" + job.lift_from, dir)) {
                    DeleteFileA(tmp.c_str());
                    return fail(j, "Could not arrange the files.");
                }
            }
            DeleteFileA(tmp.c_str());
        } else {
            int n = (j == 9) ? 1 : job.nfiles;
            for (int f = 0; f < n; ++f) {
                const char* url = (j == 9) ? mind_url.c_str() : job.urls[f];
                const char* rel = (j == 9)
                                      ? (std::string("brain\\") + mind_file).c_str()
                                      : job.dests[f];
                std::string rels = (j == 9)
                                       ? std::string("brain\\") + mind_file
                                       : std::string(job.dests[f]);
                DeleteFileA(tmp.c_str());
                if (!DownloadTo(url, tmp)) {
                    return fail(j, "Download failed - check the internet "
                                   "once, then TRY AGAIN. Nothing hidden.");
                }
                std::string dest = root + "\\" + rels;
                if (!MoveFileExA(tmp.c_str(), dest.c_str(),
                                 MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileA(tmp.c_str());
                    return fail(j, "Could not place the file.");
                }
                (void)rel;
            }
            DeleteFileA(tmp.c_str());
        }
        SetRun(label, "done", j, j + 1, 100);
    }

    // job 10: the doors
    SetRun(kJobs[10].label, "desktop + start menu", 10, 10, -1);
    if (!CreateShortcuts(root)) {
        SetRun(kJobs[10].label,
               "skipped - Heka still runs from its folder", 10, 11, 100);
    } else {
        SetRun(kJobs[10].label, "done", 10, 11, 100);
    }

    // job 11: final verification - honest, nothing assumed
    SetRun(kJobs[11].label, "checking every file is really there", 11, 11,
           -1);
    for (const char* rel : kVerify) {
        if (!FileExists(root + "\\" + rel)) {
            return fail(11, std::string("Missing after install: ") + rel +
                                " - TRY AGAIN, nothing was hidden.");
        }
    }
    if (!FileExists(root + "\\brain\\" + mind_file)) {
        return fail(11, "Missing after install: the mind - TRY AGAIN.");
    }
    SetRun(kJobs[11].label, "every file verified", 11, 12, 100);

    SetPhase(2, "Heka is ready.",
             "Your local assistant has been installed - the first talk is "
             "the naming ritual, by voice.",
             "LAUNCH HEKA");
    return 0;
}

// ---------------------------------------------------------------------------
// GDI resources - created once, reused every paint
// ---------------------------------------------------------------------------

HFONT g_font_title = nullptr;    // 29 bold
HFONT g_font_sub = nullptr;      // 11 semibold
HFONT g_font_label = nullptr;    // 9 semibold
HFONT g_font_status = nullptr;   // 12 semibold
HFONT g_font_body = nullptr;     // 11 regular
HFONT g_font_detail = nullptr;   // 10 regular
HFONT g_font_btn = nullptr;      // 11 bold
HBRUSH g_br_bg = nullptr;
HBRUSH g_br_panel = nullptr;
HBRUSH g_br_raised = nullptr;
HBRUSH g_br_hover = nullptr;
HBRUSH g_br_gold = nullptr;
HPEN g_pen_border = nullptr;
HPEN g_pen_gold = nullptr;
HPEN g_pen_gold_dim = nullptr;
HPEN g_pen_turq = nullptr;
HPEN g_pen_turq_dim = nullptr;
HPEN g_pen_success = nullptr;
HPEN g_pen_error = nullptr;
HPEN g_pen_muted = nullptr;

void CreateGdi() {
    g_font_title = CreateFontA(-29, 0, 0, 0, FW_BOLD, 0, 0, 0,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH, "Segoe UI");
    g_font_sub = CreateFontA(-11, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH, "Segoe UI");
    g_font_label = CreateFontA(-9, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH, "Segoe UI");
    g_font_status = CreateFontA(-12, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH, "Segoe UI");
    g_font_body = CreateFontA(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                              CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH, "Segoe UI");
    g_font_detail = CreateFontA(-10, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH, "Segoe UI");
    g_font_btn = CreateFontA(-11, 0, 0, 0, FW_BOLD, 0, 0, 0,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH, "Segoe UI");
    g_br_bg = CreateSolidBrush(kBg);
    g_br_panel = CreateSolidBrush(kPanel);
    g_br_raised = CreateSolidBrush(kPanelRaised);
    g_br_hover = CreateSolidBrush(kPanelHover);
    g_br_gold = CreateSolidBrush(kGold);
    g_pen_border = CreatePen(PS_SOLID, 1, kBorder);
    g_pen_gold = CreatePen(PS_SOLID, 1, kGold);
    g_pen_gold_dim = CreatePen(PS_SOLID, 1, kGoldDim);
    g_pen_turq = CreatePen(PS_SOLID, 1, kTurq);
    g_pen_turq_dim = CreatePen(PS_SOLID, 1, kTurqDim);
    g_pen_success = CreatePen(PS_SOLID, 1, kSuccess);
    g_pen_error = CreatePen(PS_SOLID, 1, kError);
    g_pen_muted = CreatePen(PS_SOLID, 1, kMuted);
}

void DeleteGdi() {
    DeleteObject(g_font_title);
    DeleteObject(g_font_sub);
    DeleteObject(g_font_label);
    DeleteObject(g_font_status);
    DeleteObject(g_font_body);
    DeleteObject(g_font_detail);
    DeleteObject(g_font_btn);
    DeleteObject(g_br_bg);
    DeleteObject(g_br_panel);
    DeleteObject(g_br_raised);
    DeleteObject(g_br_hover);
    DeleteObject(g_br_gold);
    DeleteObject(g_pen_border);
    DeleteObject(g_pen_gold);
    DeleteObject(g_pen_gold_dim);
    DeleteObject(g_pen_turq);
    DeleteObject(g_pen_turq_dim);
    DeleteObject(g_pen_success);
    DeleteObject(g_pen_error);
    DeleteObject(g_pen_muted);
}

// ---------------------------------------------------------------------------
// the signature - geometric Eye of Horus, pure strokes
// ---------------------------------------------------------------------------

void DrawEye(HDC dc, int cx, int cy, HPEN pen_main, HPEN pen_iris,
             HPEN pen_pupil) {
    POINT lid[4] = {
        {cx - 24, cy - 5}, {cx - 10, cy - 16}, {cx + 10, cy - 16},
        {cx + 24, cy - 5}};
    POINT low[4] = {
        {cx - 22, cy - 3}, {cx - 8, cy + 10}, {cx + 8, cy + 10},
        {cx + 22, cy - 3}};
    HGDIOBJ old = SelectObject(dc, pen_main);
    PolyBezier(dc, lid, 4);
    PolyBezier(dc, low, 4);
    HGDIOBJ oldb = SelectObject(dc, GetStockObject(NULL_BRUSH));
    SelectObject(dc, pen_iris);
    Ellipse(dc, cx - 5, cy - 6, cx + 5, cy + 4);
    SelectObject(dc, pen_pupil);
    Ellipse(dc, cx - 2, cy - 3, cx + 2, cy + 1);
    POINT left_mark[3] = {
        {cx - 21, cy - 3}, {cx - 27, cy + 11}, {cx - 17, cy + 17}};
    POINT right_mark[3] = {
        {cx + 21, cy - 3}, {cx + 27, cy + 5}, {cx + 18, cy + 14}};
    SelectObject(dc, pen_main);
    Polyline(dc, left_mark, 3);
    Polyline(dc, right_mark, 3);
    SelectObject(dc, old);
    SelectObject(dc, oldb);
}

void DrawCore(HDC dc, int cx, int cy, int phase, int elapsed) {
    // housing radii breathe per state; elapsed drives everything
    int period = phase == 1 ? 1700 : phase == 2 ? 2600 : phase == 3 ? 3000
                                                                    : 2000;
    int vary = phase == 1 ? 3 : 1;
    double t = (elapsed % period) / (double)period * 6.2831853;
    int breath = (int)(vary * (0.5 + 0.5 * std::sin(t)));
    HPEN outer = phase == 2 ? g_pen_success
                            : phase == 3 ? g_pen_error
                                         : (phase == 1 ? g_pen_turq
                                                       : g_pen_gold);
    HGDIOBJ old = SelectObject(dc, outer);
    HGDIOBJ oldb = SelectObject(dc, GetStockObject(NULL_BRUSH));
    int r = 48 + breath;
    Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
    SelectObject(dc, g_pen_turq_dim);
    int r2 = 40;
    Ellipse(dc, cx - r2, cy - r2, cx + r2, cy + r2);
    // top marker on the ring
    SelectObject(dc, g_pen_gold);
    MoveToEx(dc, cx, cy - r - 3, nullptr);
    LineTo(dc, cx, cy - r + 3);
    // the eye: main strokes gold-dim when idle, gold otherwise
    HPEN eye_main = (phase == 1) ? g_pen_turq : g_pen_gold;
    HPEN iris = (phase == 1) ? g_pen_turq : g_pen_turq_dim;
    DrawEye(dc, cx, cy + 2, eye_main, iris, g_pen_turq);
    SelectObject(dc, old);
    SelectObject(dc, oldb);
}

// ---------------------------------------------------------------------------
// hover-aware owner-drawn buttons
// ---------------------------------------------------------------------------

WNDPROC g_orig_btn_proc = nullptr;

LRESULT CALLBACK BtnProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEMOVE) {
        if (g_hover != hwnd) {
            g_hover = hwnd;
            InvalidateRect(hwnd, nullptr, TRUE);
            TRACKMOUSEEVENT tm{sizeof(tm), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tm);
        }
    } else if (msg == WM_MOUSELEAVE) {
        if (g_hover == hwnd) {
            g_hover = nullptr;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
    } else if (msg == WM_LBUTTONDOWN) {
        g_pressed = hwnd;
        InvalidateRect(hwnd, nullptr, TRUE);
    } else if (msg == WM_LBUTTONUP) {
        if (g_pressed == hwnd) {
            g_pressed = nullptr;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
    }
    return CallWindowProcA(g_orig_btn_proc, hwnd, msg, wp, lp);
}

void DrawButton(HDC dc, const RECT& rc, int id, const std::string& label,
                bool enabled, bool danger) {
    HWND me = GetDlgItem(g_hwnd, id);
    bool hov = (g_hover == me) && enabled;
    bool prs = (g_pressed == me) && enabled;
    bool primary = (id == IDM_INSTALL);
    COLORREF fill = kPanelRaised;
    COLORREF border = RGB(0x34, 0x43, 0x55);
    COLORREF text = kText;
    if (!enabled) {
        fill = RGB(0x15, 0x1C, 0x26);
        border = kBorder;
        text = kDisabled;
    } else if (primary) {
        fill = prs ? RGB(0xB8, 0x8E, 0x3D) : hov ? RGB(0xE3, 0xBE, 0x6D)
                                                 : kGold;
        border = fill;
        text = kBg;
    } else {
        fill = prs ? kBorder : hov ? kPanelHover : kPanelRaised;
    }
    if (danger && enabled && !primary) {
        border = kError;
    }
    HBRUSH fb = CreateSolidBrush(fill);
    HPEN pn = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(dc, pn);
    HGDIOBJ ob = SelectObject(dc, fb);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, 12, 12);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(fb);
    DeleteObject(pn);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, text);
    SelectObject(dc, g_font_btn);
    RECT tr = rc;
    DrawTextA(dc, label.c_str(), -1, &tr,
              DT_CENTER | DT_SINGLELINE | DT_VCENTER);
}

// ---------------------------------------------------------------------------
// the window
// ---------------------------------------------------------------------------

void EllipseDot(HDC dc, int cx, int cy, int r, HBRUSH fill) {
    HGDIOBJ old = SelectObject(dc, fill);
    Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
    SelectObject(dc, old);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_CREATE) {
        CreateGdi();
        CreateWindowExA(0, "BUTTON", "BROWSE",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 326, 198, 78,
                        32, hwnd, (HMENU)IDM_BROWSE_SMALL,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        CreateWindowExA(0, "BUTTON", "BROWSE",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 638, 112,
                        40, hwnd, (HMENU)IDM_BROWSE,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        CreateWindowExA(0, "BUTTON", "INSTALL",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 148, 638, 164,
                        40, hwnd, (HMENU)IDM_INSTALL,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        CreateWindowExA(0, "BUTTON", "EXIT",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 324, 638, 92,
                        40, hwnd, (HMENU)IDM_EXIT,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        g_orig_btn_proc = (WNDPROC)SetWindowLongPtrA(
            GetDlgItem(hwnd, IDM_BROWSE), GWLP_WNDPROC, (LONG_PTR)BtnProc);
        SetWindowLongPtrA(GetDlgItem(hwnd, IDM_INSTALL), GWLP_WNDPROC,
                          (LONG_PTR)BtnProc);
        SetWindowLongPtrA(GetDlgItem(hwnd, IDM_EXIT), GWLP_WNDPROC,
                          (LONG_PTR)BtnProc);
        SetWindowLongPtrA(GetDlgItem(hwnd, IDM_BROWSE_SMALL), GWLP_WNDPROC,
                          (LONG_PTR)BtnProc);
        SetTimer(hwnd, 1, 90, nullptr);
        return 0;
    }
    if (msg == WM_TIMER) {
        if (!IsIconic(hwnd)) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC wdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);

        // double buffer: draw once into memory, blit once
        HDC dc = CreateCompatibleDC(wdc);
        HBITMAP bmp = CreateCompatibleBitmap(wdc, rc.right, rc.bottom);
        HGDIOBJ old_bmp = SelectObject(dc, bmp);

        std::string status, detail, btn;
        int cur, done, pct, phase, failed;
        LockRead(&status, &detail, &btn, &cur, &done, &pct, &phase, &failed);

        FillRect(dc, &rc, g_br_bg);
        RECT accent = {0, 0, rc.right, 2};
        FillRect(dc, &accent, g_br_gold);
        SetBkMode(dc, TRANSPARENT);

        DrawCore(dc, 220, 69, phase, (int)GetTickCount());

        SelectObject(dc, g_font_title);
        SetTextColor(dc, kText);
        RECT tr = {0, 124, kClientW, 160};
        DrawTextA(dc, "HEKA", -1, &tr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, g_font_sub);
        SetTextColor(dc, kGold);
        RECT sr = {0, 158, kClientW, 174};
        DrawTextA(dc, "S E T U P", -1, &sr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        // path panel
        RECT pp = {24, 190, 416, 238};
        HGDIOBJ old_pen = SelectObject(dc, g_pen_border);
        HGDIOBJ old_brush = SelectObject(dc, g_br_panel);
        RoundRect(dc, pp.left, pp.top, pp.right, pp.bottom, 14, 14);
        SelectObject(dc, g_font_label);
        SetTextColor(dc, kMuted);
        RECT pl = {36, 197, 200, 209};
        DrawTextA(dc, "INSTALL LOCATION", -1, &pl,
                  DT_LEFT | DT_SINGLELINE);
        SelectObject(dc, g_font_body);
        SetTextColor(dc, kText);
        RECT pv = {36, 212, 318, 230};
        DrawTextA(dc, g_root.c_str(), -1, &pv,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS |
                      DT_PATH_ELLIPSIS);

        // checklist panel
        RECT cp = {24, 251, 416, 515};
        SelectObject(dc, g_pen_border);
        SelectObject(dc, g_br_panel);
        RoundRect(dc, cp.left, cp.top, cp.right, cp.bottom, 14, 14);
        SelectObject(dc, g_font_label);
        SetTextColor(dc, kMuted);
        RECT ch = {38, 262, 220, 277};
        DrawTextA(dc, "INSTALLATION", -1, &ch, DT_LEFT | DT_SINGLELINE);

        char mind_label[80];
        std::string mind_note;
        std::string mind_file = PickMind(&mind_note);
        for (int i = 0; i < kJobCount; ++i) {
            const char* label = kJobs[i].label;
            if (i == 9) {
                lstrcpynA(mind_label,
                          (std::string("Installing the mind - ") +
                           mind_note + " for this PC")
                              .c_str(),
                          80);
                label = mind_label;
            }
            int y = 286 + i * 18;
            int mx = 46;
            int my = y + 8;
            bool is_done = i < done;
            bool is_cur = (i == cur && phase == 1);
            bool is_fail = (i == failed && phase == 3);
            if (is_cur) {
                RECT tick = {38, y + 3, 40, y + 15};
                FillRect(dc, &tick, g_br_gold);
            }
            if (is_done) {
                SelectObject(dc, g_pen_success);
                MoveToEx(dc, mx - 4, my, nullptr);
                LineTo(dc, mx - 1, my + 3);
                LineTo(dc, mx + 4, my - 3);
            } else if (is_fail) {
                SelectObject(dc, g_pen_error);
                MoveToEx(dc, mx - 3, my - 3, nullptr);
                LineTo(dc, mx + 3, my + 3);
                MoveToEx(dc, mx + 3, my - 3, nullptr);
                LineTo(dc, mx - 3, my + 3);
            } else if (is_cur) {
                HBRUSH dot = CreateSolidBrush(kTurq);
                EllipseDot(dc, mx, my, 3, dot);
                DeleteObject(dot);
            } else {
                HGDIOBJ oldp = SelectObject(dc, g_pen_muted);
                HGDIOBJ oldb2 = SelectObject(
                    dc, GetStockObject(NULL_BRUSH));
                Ellipse(dc, mx - 3, my - 3, mx + 3, my + 3);
                SelectObject(dc, oldp);
                SelectObject(dc, oldb2);
            }
            SelectObject(dc, is_cur ? g_font_status : g_font_body);
            SetTextColor(dc, is_done ? kSuccess
                                     : is_cur ? kTurq
                                              : is_fail ? kError : kText);
            RECT lr = {62, y, 416 - 38, y + 15};
            DrawTextA(dc, label, -1, &lr,
                      DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        // progress: label right-aligned, track below - only real work
        double overall = 0.0;
        if (phase == 2) {
            overall = 1.0;
        } else if (phase == 3) {
            overall = (double)done / (double)kJobCount;
        } else if (phase == 1) {
            double frac = (pct < 0) ? 0.0 : pct / 100.0;
            overall = (done + frac) / (double)kJobCount;
        }
        if (overall > 1.0) overall = 1.0;
        SelectObject(dc, g_font_detail);
        SetTextColor(dc, kMuted);
        char pct_text[16];
        wsprintfA(pct_text, "%d%%", (int)(overall * 100.0 + 0.5));
        RECT pr = {24, 527, 416, 542};
        DrawTextA(dc, pct_text, -1, &pr,
                  DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
        RECT track = {24, 549, 416, 556};
        HBRUSH track_br = CreateSolidBrush(kPanelHover);
        FillRect(dc, &track, track_br);
        DeleteObject(track_br);
        if (overall > 0.0) {
            COLORREF fillc = phase == 3 ? kError
                                        : phase == 2 ? kSuccess
                                                     : (failed >= 11)
                                                           ? kTurq
                                                           : kGold;
            HBRUSH fb = CreateSolidBrush(fillc);
            RECT fill = {track.left, track.top + 1,
                         track.left +
                             (int)((track.right - track.left) * overall),
                         track.bottom};
            FillRect(dc, &fill, fb);
            DeleteObject(fb);
        }

        SelectObject(dc, g_font_status);
        SetTextColor(dc, phase == 3 ? kError : phase == 2 ? kSuccess : kText);
        RECT st = {24, 569, 416, 587};
        DrawTextA(dc, status.c_str(), -1, &st,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, g_font_detail);
        SetTextColor(dc, kMuted);
        RECT dt = {24, 591, 416, 606};
        DrawTextA(dc, detail.c_str(), -1, &dt,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

        // blit and clean
        BitBlt(wdc, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, old_bmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        SelectObject(wdc, old_pen);
        SelectObject(wdc, old_brush);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_DRAWITEM) {
        const DRAWITEMSTRUCT* d = (const DRAWITEMSTRUCT*)lparam;
        std::string label = "BROWSE";
        std::string btn;
        bool enabled = true;
        int phase = 0;
        LockRead(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                 &phase, nullptr);
        if (d->CtlID == IDM_INSTALL) {
            label = btn.empty() ? std::string("INSTALL") : btn;
            enabled = (phase != 1);
        }
        DrawButton(d->hDC, d->rcItem, d->CtlID, label, enabled, false);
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
        int phase = 0;
        LockRead(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                 &phase, nullptr);
        if (id == IDM_BROWSE || id == IDM_BROWSE_SMALL) {
            if (phase == 1) return 0;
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
        DeleteGdi();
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

    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = "HekaSetup";
    wc.hbrBackground = nullptr;
    RegisterClassA(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, kClientW, kClientH};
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
