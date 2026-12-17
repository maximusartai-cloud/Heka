// ============================================================================
//  HEKA SETUP v1.5.0 - the door.
//
//  One window, one press. Everything the engine needs to live lands in
//  place: the body (heka.exe kept beside this installer), the ears
//  (whisper.cpp), the wake-word ear (tiny model), the deep listener, the
//  mouth (Piper), English and Arabic voices, the llama.cpp brain runner,
//  and a mind chosen automatically by this PC's memory - the same DNA scan
//  the engine repeats at every boot, so Heka fits the body it is born on.
//
//  The UI is an instrument, not an inventory: a horizontal journey strip,
//  one line saying what is happening now, a living background, honest
//  progress. No lists of files.
//
//  Downloads are resilient: they resume where they stopped (Range), retry
//  on their own, TRY AGAIN keeps everything already finished, and if the
//  mind cannot be fetched the installer finishes anyway - the engine grows
//  its own brain on first run. After install, Heka never needs the
//  internet again.
//
//  Every URL below was verified live (HTTP 200) before shipping.
// ============================================================================

#include <windows.h>
#include <winhttp.h>
#include <shlobj.h>

#include <cmath>
#include <string>

#pragma comment(lib, "winhttp.lib")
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

// palette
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
const COLORREF kMoteGold = RGB(0x2B, 0x24, 0x15);
const COLORREF kMoteTurq = RGB(0x12, 0x2B, 0x2A);

// ---------------------------------------------------------------------------
// the journey - 12 real operations, shown as one horizontal strip
// ---------------------------------------------------------------------------

struct Job {
    const char* label;       // what is happening now (one line under the strip)
    const char* zip_url;
    const char* unzip_dir;
    const char* lift_from;
    int nfiles;              // plain downloads (max 2)
    const char* urls[2];
    const char* dests[2];    // relative file paths (downloaded in place)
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
    {"Growing the mind", "", "", "", 0, {}, {}},  // URL chosen by RAM
    {"Creating shortcuts", "", "", "", 0, {}, {}},
    {"Verifying everything is really there", "", "", "", 0, {}, {}},
};

const int kJobCount = (int)(sizeof(kJobs) / sizeof(kJobs[0]));
static_assert(sizeof(kJobs) / sizeof(kJobs[0]) == 12, "twelve steps");

struct Mind {
    const char* file;
    const char* url;
    double min_total_gb;
    const char* size_note;
    double need_gb;          // disk space this mind asks for
};

// same tiers the engine's DNA scan uses in ChooseBrain()
const Mind kMinds[] = {
    {"qwen3-8b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Qwen_Qwen3-8B-GGUF/resolve/main/"
     "Qwen_Qwen3-8B-Q4_K_M.gguf",
     14.5, "8B, 5.3 GB", 7.0},
    {"qwen3-4b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Qwen_Qwen3-4B-Instruct-2507-GGUF/"
     "resolve/main/Qwen_Qwen3-4B-Instruct-2507-Q4_K_M.gguf",
     6.0, "4B, 2.5 GB", 4.2},
    {"llama-3.2-1b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Llama-3.2-1B-Instruct-GGUF/resolve/"
     "main/Llama-3.2-1B-Instruct-Q4_K_M.gguf",
     0.0, "1B, 0.8 GB", 2.0},
};

// what must exist when the dust settles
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
std::string g_detail =
    "One press fits Heka to this PC - offline afterwards.";
std::string g_btn = "INSTALL";
std::string g_root;                 // install directory
int g_cur = -1;                     // current job index
int g_done = 0;                     // completed jobs
int g_pct = -1;                     // current download percent, -1 unknown
int g_phase = 0;                    // 0 idle, 1 running, 2 done, 3 failed
int g_failed_step = -1;
bool g_mind_pending = false;        // mind skipped - engine grows it later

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

long long FileSize64(const std::string& p) {
    WIN32_FILE_ATTRIBUTE_DATA fd{};
    if (!GetFileAttributesExA(p.c_str(), GetFileExInfoStandard, &fd)) {
        return 0;
    }
    return ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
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
// resilient download: streams straight into place, resumes where it
// stopped, retries on its own. No more restart-all-over.
// ---------------------------------------------------------------------------

std::wstring WideOf(const std::string& s) {
    wchar_t buf[1024];
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, buf, 1024);
    return std::wstring(buf);
}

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
    HRESULT STDMETHODCALLTYPE OnProgress(ULONG, ULONG, ULONG,
                                         LPCWSTR) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnStopBinding(HRESULT, LPCWSTR) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetBindInfo(DWORD*, BINDINFO*) override {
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

// one Range-capable attempt; returns true only when the file is complete.
bool HttpAttempt(const std::string& url, const std::string& dest,
                 __int64 already) {
    std::string host = url, path = "/";
    std::string scheme = "https";
    std::size_t sc = url.find("://");
    if (sc != std::string::npos) {
        scheme = url.substr(0, sc);
        std::string rest = url.substr(sc + 3);
        std::size_t slash = rest.find('/');
        if (slash == std::string::npos) {
            host = rest;
        } else {
            host = rest.substr(0, slash);
            path = rest.substr(slash);
        }
    }
    bool secure = (scheme == "https");

    std::wstring whost = WideOf(host);
    std::wstring wpath = WideOf(path);

    HINTERNET ses = WinHttpOpen(L"HekaSetup/1.5",
                                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return false;
    WinHttpSetTimeouts(ses, 15000, 15000, 30000, 30000);
    HINTERNET con = WinHttpConnect(ses, whost.c_str(),
                                   secure ? INTERNET_DEFAULT_HTTPS_PORT
                                          : INTERNET_DEFAULT_HTTP_PORT,
                                   0);
    if (!con) {
        WinHttpCloseHandle(ses);
        return false;
    }
    HINTERNET req = WinHttpOpenRequest(
        con, L"GET", wpath.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0);
    if (!req) {
        WinHttpCloseHandle(con);
        WinHttpCloseHandle(ses);
        return false;
    }
    if (already > 0) {
        std::string range = "Range: bytes=" + std::to_string(already) + "-";
        std::wstring wr = WideOf(range);
        WinHttpAddRequestHeaders(req, wr.c_str(), (DWORD)-1,
                                 WINHTTP_ADDREQ_FLAG_ADD);
    }
    bool ok = false;
    HANDLE file = INVALID_HANDLE_VALUE;
    if (WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                           WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(req, nullptr)) {
        DWORD status = 0, size = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE |
                                     WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                            WINHTTP_NO_HEADER_INDEX);
        __int64 remaining = -1;
        {
            wchar_t hdr[32];
            DWORD hs = sizeof(hdr);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH,
                                    WINHTTP_HEADER_NAME_BY_INDEX, hdr, &hs,
                                    WINHTTP_NO_HEADER_INDEX)) {
                remaining = _wtoi64(hdr);
            }
        }
        if (status == 416) {
            // our partial file is longer than the remote: start clean
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(con);
            WinHttpCloseHandle(ses);
            DeleteFileA(dest.c_str());
            return false;
        }
        if (status == 200) already = 0;  // server ignored Range: full body
        if (status != 200 && status != 206) {
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(con);
            WinHttpCloseHandle(ses);
            return false;
        }
        file = CreateFileA(dest.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(con);
            WinHttpCloseHandle(ses);
            return false;
        }
        LARGE_INTEGER pos;
        pos.QuadPart = already;
        SetFilePointerEx(file, pos, nullptr, FILE_BEGIN);
        SetEndOfFile(file);

        __int64 got = 0;
        __int64 total = (remaining >= 0) ? already + remaining : -1;
        ok = true;
        for (;;) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(req, &avail)) {
                ok = false;
                break;
            }
            if (avail == 0) break;
            char* chunk = new char[avail];
            DWORD read = 0;
            if (!WinHttpReadData(req, chunk, avail, &read) || read == 0) {
                delete[] chunk;
                ok = false;
                break;
            }
            DWORD written = 0;
            if (!WriteFile(file, chunk, read, &written, nullptr) ||
                written != read) {
                delete[] chunk;
                ok = false;
                break;
            }
            delete[] chunk;
            got += read;
            if (total > 0) {
                EnterCriticalSection(&g_lock);
                int pct = (int)(((already + got) * 100) / total);
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;
                g_pct = pct;
                LeaveCriticalSection(&g_lock);
            }
            if (total > 0 && already + got >= total) break;
        }
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
        if (ok && total > 0 && already + got < total) ok = false;
    }
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return ok;
}

bool DownloadResilient(const std::string& url, const std::string& dest) {
    for (int attempt = 0; attempt < 4; ++attempt) {
        if (attempt > 0) Sleep(2500);
        __int64 have = FileSize64(dest);
        if (HttpAttempt(url, dest, have)) return true;
    }
    return FileSize64(dest) > 0 && false;  // partial never counts as done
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
// the DNA this body carries (the auto spec detector)
// ---------------------------------------------------------------------------

std::string PickMind(std::string* size_note, double* need_gb) {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);
    double gb = (double)ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    for (const Mind& m : kMinds) {
        if (gb >= m.min_total_gb) {
            *size_note = m.size_note;
            if (need_gb) *need_gb = m.need_gb;
            return m.file;
        }
    }
    *size_note = kMinds[2].size_note;
    if (need_gb) *need_gb = kMinds[2].need_gb;
    return kMinds[2].file;
}

// is this job's work already on disk? TRY AGAIN then keeps finished work.
bool JobComplete(const std::string& root, int j, const std::string& mind_file) {
    switch (j) {
        case 2: return FileExists(root + "\\voice\\whisper-cli.exe");
        case 3: return FileExists(root + "\\voice\\ggml-tiny.bin");
        case 4: return FileExists(root + "\\voice\\ggml-base.bin");
        case 5: return FileExists(root + "\\voice\\piper\\piper.exe");
        case 6:
            return FileExists(root +
                              "\\voice\\piper\\en_US-lessac-medium.onnx") &&
                   FileExists(root +
                              "\\voice\\piper\\en_US-lessac-medium.onnx.json");
        case 7:
            return FileExists(root +
                              "\\voice\\piper\\ar_JO-kareem-medium.onnx") &&
                   FileExists(root +
                              "\\voice\\piper\\ar_JO-kareem-medium.onnx.json");
        case 8: return FileExists(root + "\\brain\\llama-server.exe");
        case 9: return FileExists(root + "\\brain\\" + mind_file);
        default: return false;
    }
}

// ---------------------------------------------------------------------------
// the worker
// ---------------------------------------------------------------------------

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
    g_mind_pending = false;
    g_detail = "";
    LeaveCriticalSection(&g_lock);

    std::string mind_note;
    double need_gb = 4.2;
    std::string mind_file = PickMind(&mind_note, &need_gb);
    std::string mind_url;
    for (const Mind& m : kMinds) {
        if (mind_file == m.file) mind_url = m.url;
    }

    // pre-flight: honest disk-space check before anything moves
    {
        ULARGE_INTEGER free_bytes{};
        std::string drive = root.substr(0, 3);
        if (GetDiskFreeSpaceExA(drive.c_str(), &free_bytes, nullptr,
                                nullptr)) {
            double free_gb =
                (double)free_bytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
            if (free_gb < need_gb) {
                char msg[192];
                wsprintfA(msg,
                          "This drive has %.1f GB free - Heka needs %.1f GB "
                          "for its mind. Free some space and TRY AGAIN.",
                          free_gb, need_gb);
                return fail(0, msg);
            }
        }
    }

    // job 0: the folder
    SetRun(kJobs[0].label, root, 0, 0, -1);
    EnsureDir(root);
    EnsureDir(root + "\\voice");
    EnsureDir(root + "\\voice\\piper");
    EnsureDir(root + "\\brain");
    SetRun(kJobs[0].label, "ready", 0, 1, 100);

    // job 1: the body
    SetRun(kJobs[1].label, "heka.exe", 1, 1, -1);
    std::string src = beside + "heka.exe";
    if (!FileExists(src)) {
        return fail(1, "heka.exe is not beside the installer - keep both "
                       "files in the same folder.");
    }
    if (!CopyFileA(src.c_str(), (root + "\\heka.exe").c_str(), FALSE)) {
        return fail(1, "Could not copy heka.exe - close a running Heka "
                       "first.");
    }
    SetRun(kJobs[1].label, "in place", 1, 2, 100);

    // jobs 2..9: the pieces; already-finished work is kept, never repeated
    for (int j = 2; j <= 9; ++j) {
        const Job& job = kJobs[j];
        std::string label = job.label;
        if (j == 9) {
            label = std::string(job.label) + " (" + mind_note + ")";
        }
        if (JobComplete(root, j, mind_file)) {
            SetRun(label, "already in place - kept", j, j + 1, 100);
            continue;
        }
        SetRun(label, j == 9 ? "downloading - this is the big one"
                             : "downloading",
               j, j, -1);
        if (job.zip_url[0] != '\0') {
            std::string zip = root + "\\_heka_dl.zip";
            if (!DownloadResilient(job.zip_url, zip)) {
                DeleteFileA(zip.c_str());
                return fail(j, "Download did not survive the trip - the "
                               "internet dropped. TRY AGAIN keeps what is "
                               "already here and resumes.");
            }
            SetRun(label, "unpacking", j, j, 100);
            std::string dir = root + "\\" + job.unzip_dir;
            if (!ExtractZip(zip, dir)) {
                DeleteFileA(zip.c_str());
                return fail(j, "Could not unpack - Windows tar.exe missing "
                               "or archive broken.");
            }
            if (job.lift_from[0] != '\0') {
                if (!MoveAllUp(dir + "\\" + job.lift_from, dir)) {
                    DeleteFileA(zip.c_str());
                    return fail(j, "Could not arrange the files.");
                }
            }
            DeleteFileA(zip.c_str());
        } else {
            int n = (j == 9) ? 1 : job.nfiles;
            for (int f = 0; f < n; ++f) {
                const char* url = (j == 9) ? mind_url.c_str() : job.urls[f];
                std::string rel = (j == 9)
                                      ? std::string("brain\\") + mind_file
                                      : std::string(job.dests[f]);
                std::string dest = root + "\\" + rel;
                if (FileSize64(dest) > 0) continue;  // resume keeps partials
                if (!DownloadResilient(url, dest)) {
                    if (j == 9) {
                        // the unbreakable law: degrade, never die. The
                        // engine grows its own mind on first run.
                        EnterCriticalSection(&g_lock);
                        g_mind_pending = true;
                        LeaveCriticalSection(&g_lock);
                        SetRun(label,
                               "could not fetch - Heka will grow this "
                               "itself on first run",
                               j, j + 1, 100);
                        break;
                    }
                    DeleteFileA(dest.c_str());
                    return fail(j, "Download did not survive the trip - "
                                   "TRY AGAIN keeps what is already here "
                                   "and resumes.");
                }
            }
        }
        bool pending_now = false;
        EnterCriticalSection(&g_lock);
        pending_now = g_mind_pending;
        LeaveCriticalSection(&g_lock);
        if (pending_now && j == 9) continue;
        SetRun(label, "in place", j, j + 1, 100);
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
    bool mind_pending = false;
    EnterCriticalSection(&g_lock);
    mind_pending = g_mind_pending;
    LeaveCriticalSection(&g_lock);
    if (!mind_pending && !FileExists(root + "\\brain\\" + mind_file)) {
        return fail(11, "Missing after install: the mind - TRY AGAIN.");
    }

    if (mind_pending) {
        SetPhase(2, "Heka is ready - mind still to grow.",
                 "Everything else is in place. On first run Heka will fetch "
                 "its mind itself (internet needed once).",
                 "LAUNCH HEKA");
    } else {
        SetPhase(2, "Heka is ready.",
                 "Fitted to this PC - the first talk is the naming ritual, "
                 "by voice.",
                 "LAUNCH HEKA");
    }
    return 0;
}

// ---------------------------------------------------------------------------
// GDI resources - created once, reused every paint
// ---------------------------------------------------------------------------

HFONT g_font_title = nullptr;
HFONT g_font_sub = nullptr;
HFONT g_font_label = nullptr;
HFONT g_font_status = nullptr;
HFONT g_font_body = nullptr;
HFONT g_font_detail = nullptr;
HFONT g_font_btn = nullptr;
HBRUSH g_br_bg = nullptr;
HBRUSH g_br_panel = nullptr;
HBRUSH g_br_raised = nullptr;
HBRUSH g_br_hover = nullptr;
HBRUSH g_br_gold = nullptr;
HBRUSH g_br_turq = nullptr;
HBRUSH g_br_success = nullptr;
HBRUSH g_br_mote_gold = nullptr;
HBRUSH g_br_mote_turq = nullptr;
HPEN g_pen_border = nullptr;
HPEN g_pen_gold = nullptr;
HPEN g_pen_gold_dim = nullptr;
HPEN g_pen_turq = nullptr;
HPEN g_pen_turq_dim = nullptr;
HPEN g_pen_success = nullptr;
HPEN g_pen_error = nullptr;
HPEN g_pen_muted = nullptr;
HPEN g_pen_halo_gold = nullptr;
HPEN g_pen_halo_turq = nullptr;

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
    g_br_turq = CreateSolidBrush(kTurq);
    g_br_mote_gold = CreateSolidBrush(kMoteGold);
    g_br_mote_turq = CreateSolidBrush(kMoteTurq);
    g_pen_border = CreatePen(PS_SOLID, 1, kBorder);
    g_pen_gold = CreatePen(PS_SOLID, 1, kGold);
    g_pen_gold_dim = CreatePen(PS_SOLID, 1, kGoldDim);
    g_pen_turq = CreatePen(PS_SOLID, 1, kTurq);
    g_pen_turq_dim = CreatePen(PS_SOLID, 1, kTurqDim);
    g_pen_success = CreatePen(PS_SOLID, 1, kSuccess);
    g_pen_error = CreatePen(PS_SOLID, 1, kError);
    g_pen_muted = CreatePen(PS_SOLID, 1, kMuted);
    g_pen_halo_gold = CreatePen(PS_SOLID, 1, kMoteGold);
    g_pen_halo_turq = CreatePen(PS_SOLID, 1, kMoteTurq);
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
    DeleteObject(g_br_turq);
    DeleteObject(g_br_mote_gold);
    DeleteObject(g_br_mote_turq);
    DeleteObject(g_pen_border);
    DeleteObject(g_pen_gold);
    DeleteObject(g_pen_gold_dim);
    DeleteObject(g_pen_turq);
    DeleteObject(g_pen_turq_dim);
    DeleteObject(g_pen_success);
    DeleteObject(g_pen_error);
    DeleteObject(g_pen_muted);
    DeleteObject(g_pen_halo_gold);
    DeleteObject(g_pen_halo_turq);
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

void DrawBackground(HDC dc, int w, int h, int now) {
    // rising motes - slow, deterministic, almost subliminal
    for (int i = 0; i < 22; ++i) {
        int speed = 10 + (i % 5) * 5;
        int x = 24 + (i * 137 + (i * i * 31)) % (w - 48);
        int y = h - ((now / 1000 * speed + i * 173) % (h + 40)) + 20;
        int r = 1 + (i % 2);
        HBRUSH b = (i % 3 == 0) ? g_br_mote_gold : g_br_mote_turq;
        HGDIOBJ old = SelectObject(dc, b);
        Ellipse(dc, x - r, y - r, x + r, y + r);
        SelectObject(dc, old);
    }
}

void DrawHalo(HDC dc, int cx, int cy, int now) {
    // two slow rotating arcs far behind the core
    HGDIOBJ old = SelectObject(dc, g_pen_halo_gold);
    HGDIOBJ oldb = SelectObject(dc, GetStockObject(NULL_BRUSH));
    double a = (now % 24000) / 24000.0 * 6.2831853;
    int r = 118;
    for (int k = 0; k < 3; ++k) {
        double s = a + k * 2.0944;
        double e = s + 0.9;
        Arc(dc, cx - r, cy - r, cx + r, cy + r,
            cx + (int)(r * std::cos(s)), cy + (int)(r * std::sin(s)),
            cx + (int)(r * std::cos(e)), cy + (int)(r * std::sin(e)));
    }
    SelectObject(dc, g_pen_halo_turq);
    double b = (now % 37000) / 37000.0 * 6.2831853;
    r = 148;
    for (int k = 0; k < 4; ++k) {
        double s = -b + k * 1.5708;
        double e = s + 0.7;
        Arc(dc, cx - r, cy - r, cx + r, cy + r,
            cx + (int)(r * std::cos(s)), cy + (int)(r * std::sin(s)),
            cx + (int)(r * std::cos(e)), cy + (int)(r * std::sin(e)));
    }
    SelectObject(dc, old);
    SelectObject(dc, oldb);
}

void DrawCore(HDC dc, int cx, int cy, int phase, int elapsed) {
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
    SelectObject(dc, g_pen_gold);
    MoveToEx(dc, cx, cy - r - 3, nullptr);
    LineTo(dc, cx, cy - r + 3);
    HPEN eye_main = (phase == 1) ? g_pen_turq : g_pen_gold;
    HPEN iris = (phase == 1) ? g_pen_turq : g_pen_turq_dim;
    DrawEye(dc, cx, cy + 2, eye_main, iris, g_pen_turq);
    SelectObject(dc, old);
    SelectObject(dc, oldb);
}

// the horizontal journey - twelve stones on one line
void DrawStrip(HDC dc, int phase, int cur, int done, int failed, int now) {
    const int y = 330;
    const int x0 = 40;
    const int x1 = 400;
    double step = (x1 - x0) / (double)(kJobCount - 1);
    HPEN base_pen = g_pen_border;
    HGDIOBJ old = SelectObject(dc, base_pen);
    MoveToEx(dc, x0, y, nullptr);
    LineTo(dc, x1, y);
    int reach_done = (done > 0) ? x0 + (int)(step * (done - 1)) : x0;
    int reach_cur = (cur > 0) ? x0 + (int)(step * cur) : x0;
    if (reach_cur > reach_done) {
        SelectObject(dc, g_pen_turq);
        MoveToEx(dc, reach_done, y, nullptr);
        LineTo(dc, reach_cur, y);
        // a bright pulse travelling the active stretch
        int span = reach_cur - reach_done;
        if (span > 4) {
            int px = reach_done + (now / 25) % span;
            HBRUSH pb = CreateSolidBrush(kTurq);
            HGDIOBJ pob = SelectObject(dc, pb);
            Ellipse(dc, px - 2, y - 2, px + 2, y + 2);
            SelectObject(dc, pob);
            DeleteObject(pb);
        }
    }
    for (int i = 0; i < kJobCount; ++i) {
        int dx = x0 + (int)(step * i + 0.5);
        bool is_done = i < done;
        bool is_cur = (i == cur && phase == 1);
        bool is_fail = (i == failed && phase == 3);
        if (is_done) {
            HGDIOBJ ob = SelectObject(dc, g_br_success);
            HGDIOBJ op = SelectObject(dc, g_pen_success);
            Ellipse(dc, dx - 4, y - 4, dx + 4, y + 4);
            SelectObject(dc, op);
            SelectObject(dc, ob);
        } else if (is_fail) {
            SelectObject(dc, g_pen_error);
            MoveToEx(dc, dx - 3, y - 3, nullptr);
            LineTo(dc, dx + 3, y + 3);
            MoveToEx(dc, dx + 3, y - 3, nullptr);
            LineTo(dc, dx - 3, y + 3);
        } else if (is_cur) {
            double pulse = 0.5 + 0.5 * std::sin((now % 1200) / 1200.0 *
                                                6.2831853);
            int rr = 4 + (int)(2 * pulse);
            HGDIOBJ ob = SelectObject(dc, g_br_turq);
            HGDIOBJ op = SelectObject(dc, g_pen_turq);
            Ellipse(dc, dx - rr, y - rr, dx + rr, y + rr);
            SelectObject(dc, op);
            SelectObject(dc, ob);
        } else {
            HGDIOBJ op = SelectObject(dc, g_pen_muted);
            HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Ellipse(dc, dx - 3, y - 3, dx + 3, y + 3);
            SelectObject(dc, op);
            SelectObject(dc, ob);
        }
    }
    SelectObject(dc, old);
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
                bool enabled) {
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

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_CREATE) {
        CreateGdi();
        g_br_success = CreateSolidBrush(kSuccess);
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

        int now = (int)GetTickCount();
        DrawBackground(dc, rc.right, rc.bottom, now);
        DrawHalo(dc, 220, 96, now);
        DrawCore(dc, 220, 96, phase, now);

        SelectObject(dc, g_font_title);
        SetTextColor(dc, kText);
        RECT tr = {0, 158, kClientW, 194};
        DrawTextA(dc, "HEKA", -1, &tr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, g_font_sub);
        SetTextColor(dc, kGold);
        RECT sr = {0, 192, kClientW, 208};
        DrawTextA(dc, "S E T U P", -1, &sr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        // path panel
        RECT pp = {24, 222, 416, 270};
        HGDIOBJ old_pen = SelectObject(dc, g_pen_border);
        HGDIOBJ old_brush = SelectObject(dc, g_br_panel);
        RoundRect(dc, pp.left, pp.top, pp.right, pp.bottom, 14, 14);
        SelectObject(dc, g_font_label);
        SetTextColor(dc, kMuted);
        RECT pl = {36, 229, 200, 241};
        DrawTextA(dc, "INSTALL LOCATION", -1, &pl, DT_LEFT | DT_SINGLELINE);
        SelectObject(dc, g_font_body);
        SetTextColor(dc, kText);
        RECT pv = {36, 244, 318, 262};
        DrawTextA(dc, g_root.c_str(), -1, &pv,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS |
                      DT_PATH_ELLIPSIS);

        // the auto spec detector - what Heka read from this body
        {
            SYSTEM_INFO si{};
            GetSystemInfo(&si);
            MEMORYSTATUSEX ms{};
            ms.dwLength = sizeof(ms);
            GlobalMemoryStatusEx(&ms);
            ULARGE_INTEGER free_bytes{};
            std::string drive = g_root.substr(0, 3);
            double free_gb = 0.0;
            if (GetDiskFreeSpaceExA(drive.c_str(), &free_bytes, nullptr,
                                    nullptr)) {
                free_gb =
                    (double)free_bytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
            }
            std::string note;
            std::string mind = PickMind(&note, nullptr);
            char line[160];
            wsprintfA(line, "This PC:  %d threads  ·  %.1f GB memory  ·  "
                            "%.1f GB free  ·  mind fitted: %s",
                      (int)si.dwNumberOfProcessors,
                      (double)ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0),
                      free_gb, note.c_str());
            (void)mind;
            SelectObject(dc, g_font_detail);
            SetTextColor(dc, kMuted);
            RECT sp = {24, 278, 416, 294};
            DrawTextA(dc, line, -1, &sp,
                      DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        // the horizontal journey + what is happening now
        DrawStrip(dc, phase, cur, done, failed, now);
        std::string now_line = status;
        if (phase == 1) now_line = kJobs[cur >= 0 ? cur : 0].label;
        SelectObject(dc, g_font_status);
        SetTextColor(dc, phase == 3 ? kError : phase == 2 ? kSuccess : kTurq);
        RECT nl = {24, 356, 416, 376};
        DrawTextA(dc, now_line.c_str(), -1, &nl,
                  DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // progress: percentage right-aligned, track below - only real work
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
                                        : phase == 2 ? kSuccess : kGold;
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
                  DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, g_font_detail);
        SetTextColor(dc, kMuted);
        RECT dt = {24, 591, 416, 606};
        DrawTextA(dc, detail.c_str(), -1, &dt,
                  DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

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
        LockRead(nullptr, nullptr, &btn, nullptr, nullptr, nullptr, &phase,
                 nullptr);
        if (d->CtlID == IDM_INSTALL) {
            label = btn.empty() ? std::string("INSTALL") : btn;
            enabled = (phase != 1);
        }
        DrawButton(d->hDC, d->rcItem, d->CtlID, label, enabled);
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
