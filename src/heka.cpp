// ============================================================================
//  HEKA v1.5.1 - the unnamed, self-fitting, offline AI. Voice only.
//
//  In ancient Egypt, heka was the force that turns a spoken word into
//  reality. This engine honors that: it has no name until the user SPEAKS
//  its name. There is no keyboard interface. There are no slash commands.
//  Configuration is conversation. The voice is the only door.
//
//  Interaction model
//    - The wake word: Heka's ear never sleeps. Say its name and the
//      conversation starts by itself - no button, no hotkey. The window's
//      TALK button (or a tray click) remains only as the backup door:
//      beep, speak for ~7s, beep, it thinks, it answers out loud, in the
//      language you spoke.
//    - First contact: on the very first launch the spoken ritual begins
//      by itself - name, tone, voice, autostart consent.
//    - Mouths: every Piper voice found in voice\piper\ is auto-detected
//      (19 languages ship with the installer; any Piper voice can be
//      dropped in, including a custom voice set as main in soul.ini).
//    - Everything that used to be a command is now a spoken request;
//      the brain marks the intent and the engine performs it.
//
//  There is no typable surface in this program. By design.
// ============================================================================

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <urlmon.h>

#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "urlmon.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {

constexpr wchar_t kHost[] = L"127.0.0.1";
constexpr INTERNET_PORT kPort = 8317;
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr int IDM_TALK = 1001;
constexpr int IDM_EXIT = 1002;
constexpr UINT WM_STATE = WM_APP + 3;       // window repaint on state change
constexpr int kRecordMs = 7000;             // listening window per turn
constexpr int kWakeRecordMs = 2600;         // wake-word sweep per breath
constexpr std::size_t kMaxHistoryMessages = 24;

// ---------------------------------------------------------------------------
// configuration (soul.ini lives next to the exe)
// ---------------------------------------------------------------------------

std::string g_config_path;
std::string g_name;
std::string g_persona = "butler";
std::string g_register = "normal";
std::string g_main_voice;
std::string g_autostart_wanted = "no";
bool g_first_run = false;

std::string ConfigDir() {
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string dir(path);
    std::size_t slash = dir.find_last_of("\\/");
    return (slash == std::string::npos) ? "." : dir.substr(0, slash + 1);
}

std::string ReadFileText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void WriteFileText(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

std::string ConfigValue(const std::string& raw, const std::string& key) {
    std::istringstream ss(raw);
    std::string line;
    while (std::getline(ss, line)) {
        if (line.rfind(key + "=", 0) == 0) return line.substr(key.size() + 1);
    }
    return "";
}

void SaveConfig() {
    std::string out;
    out += "name=" + g_name + "\n";
    out += "persona=" + g_persona + "\n";
    out += "register=" + g_register + "\n";
    if (!g_main_voice.empty()) out += "voice=" + g_main_voice + "\n";
    out += "autostart=" + g_autostart_wanted + "\n";
    WriteFileText(g_config_path, out);
}

void LoadConfig() {
    g_config_path = ConfigDir() + "soul.ini";
    std::string raw = ReadFileText(g_config_path);
    if (raw.empty()) {
        g_first_run = true;
        return;
    }
    g_name = ConfigValue(raw, "name");
    g_persona = ConfigValue(raw, "persona");
    if (g_persona.empty()) g_persona = "butler";
    g_register = ConfigValue(raw, "register");
    if (g_register.empty()) g_register = "normal";
    g_main_voice = ConfigValue(raw, "voice");
    g_autostart_wanted = ConfigValue(raw, "autostart");
    if (g_autostart_wanted.empty()) g_autostart_wanted = "no";
}

// ---------------------------------------------------------------------------
// DNA scan - the engine reads the body it is born on
// ---------------------------------------------------------------------------

struct Dna {
    unsigned cores = 0;
    double ram_total_gb = 0;
    double ram_avail_gb = 0;
    double disk_free_gb = 0;
    int battery_percent = -1;
    bool charging = false;
};

Dna ScanDna() {
    Dna d;
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    d.cores = si.dwNumberOfProcessors;

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);
    d.ram_total_gb = ms.ullTotalPhys / (1024.0 * 1024 * 1024);
    d.ram_avail_gb = ms.ullAvailPhys / (1024.0 * 1024 * 1024);

    ULARGE_INTEGER freeq{};
    if (GetDiskFreeSpaceExA(".", &freeq, nullptr, nullptr)) {
        d.disk_free_gb = freeq.QuadPart / (1024.0 * 1024 * 1024);
    }

    SYSTEM_POWER_STATUS ps{};
    if (GetSystemPowerStatus(&ps) && !(ps.BatteryFlag & 128) &&
        ps.BatteryLifePercent != 255) {
        d.battery_percent = ps.BatteryLifePercent;
        d.charging = (ps.ACLineStatus == 1);
    }
    return d;
}

std::string DnaText(const Dna& d) {
    std::ostringstream ss;
    ss << d.cores << " cores, " << static_cast<int>(d.ram_total_gb)
       << " gigabytes of memory, " << static_cast<int>(d.disk_free_gb)
       << " gigabytes of disk free";
    if (d.battery_percent >= 0) {
        ss << ", battery at " << d.battery_percent << " percent"
           << (d.charging ? " and charging" : "");
    }
    return ss.str();
}

extern "C" __declspec(dllimport) BOOL __stdcall
InternetGetConnectedState(LPDWORD flags, DWORD reserved);

bool Online() {
    DWORD flags = 0;
    return InternetGetConnectedState(&flags, 0) != 0;
}

// ---------------------------------------------------------------------------
// brain selection - capability fits the body
// ---------------------------------------------------------------------------

struct BrainTier {
    double min_total_ram;
    double approx_mb;
    const char* file;
    const char* url;
    int context;
};

const BrainTier kTiers[] = {
    {14.5, 5300, "qwen3-8b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Qwen_Qwen3-8B-GGUF/resolve/main/Qwen_Qwen3-8B-Q4_K_M.gguf",
     8192},
    {6.0, 2500, "qwen3-4b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Qwen_Qwen3-4B-Instruct-2507-GGUF/resolve/main/Qwen_Qwen3-4B-Instruct-2507-Q4_K_M.gguf",
     4096},
    {0.0, 900, "llama-3.2-1b-instruct-q4_k_m.gguf",
     "https://huggingface.co/bartowski/Llama-3.2-1B-Instruct-GGUF/resolve/main/Llama-3.2-1B-Instruct-Q4_K_M.gguf",
     2048},
};

std::string g_model;
int g_context = 2048;
unsigned g_threads = 4;
std::string g_dna_note;

std::string FindLocalFile(const std::string& name) {
    std::string here = ConfigDir() + name;
    if (GetFileAttributesA(here.c_str()) != INVALID_FILE_ATTRIBUTES) return here;
    std::string inBrain = ConfigDir() + "brain\\" + name;
    if (GetFileAttributesA(inBrain.c_str()) != INVALID_FILE_ATTRIBUTES) return inBrain;
    return "";
}

unsigned long long FileSizeMb(const std::string& path) {
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    CloseHandle(h);
    return static_cast<unsigned long long>(size.QuadPart / (1024 * 1024));
}

bool DownloadFile(const std::string& url, const std::string& dest) {
    HRESULT hr = URLDownloadToFileA(nullptr, url.c_str(), dest.c_str(), 0, nullptr);
    return SUCCEEDED(hr) &&
           GetFileAttributesA(dest.c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string BrainDir() {
    std::string dir = ConfigDir() + "brain";
    if (GetFileAttributesA(dir.c_str()) != INVALID_FILE_ATTRIBUTES) return dir + "\\";
    return ConfigDir();
}

std::string LocateServer() {
    const char* candidates[] = {
        "llama-server.exe", "brain\\llama-server.exe",
        "C:\\Max\\llama-server.exe", "C:\\Heka\\brain\\llama-server.exe",
    };
    char self_dir[MAX_PATH];
    GetModuleFileNameA(nullptr, self_dir, MAX_PATH);
    std::string sdir(self_dir);
    std::size_t slash = sdir.find_last_of("\\/");
    sdir = sdir.substr(0, slash + 1);
    for (const char* c : candidates) {
        std::string p = (c[1] != ':') ? (sdir + c) : std::string(c);
        if (GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    }
    return "";
}

std::string g_server_path;

void ChooseBrain() {
    Dna d = ScanDna();

    g_threads = d.cores / 2;
    if (g_threads < 2) g_threads = 2;
    if (g_threads > 8) g_threads = 8;

    double budget = (d.ram_avail_gb > 2.6) ? (d.ram_avail_gb - 2.6) : 0.0;

    const BrainTier* want = &kTiers[2];
    for (const BrainTier& t : kTiers) {
        if (d.ram_total_gb >= t.min_total_ram && t.approx_mb / 1024.0 <= budget) {
            want = &t;
            break;
        }
    }

    std::string have = FindLocalFile(want->file);
    if (have.empty()) {
        WIN32_FIND_DATAA fd{};
        HANDLE h = FindFirstFileA((BrainDir() + "*.gguf").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            std::string fallback = BrainDir() + fd.cFileName;
            FindClose(h);
            unsigned long long mb = FileSizeMb(fallback);
            g_model = fallback;
            g_context = (mb >= 4500) ? 8192 : (mb >= 2000) ? 4096 : 2048;
            g_dna_note = "using the brain already on this body";
            return;
        }
        if (Online()) {
            std::string dest = BrainDir() + want->file;
            if (DownloadFile(want->url, dest)) {
                g_model = dest;
                g_context = want->context;
                g_dna_note = "grew a brain to fit this body";
                return;
            }
            DeleteFileA(dest.c_str());
        }
        g_model = want->file;
        g_context = want->context;
        g_dna_note = "no brain on the body and none could be grown - "
                     "connect to the internet once, or place a .gguf in brain\\";
        return;
    }

    unsigned long long mb = FileSizeMb(have);
    g_model = have;
    g_context = (mb >= 4500) ? 8192 : (mb >= 2000) ? 4096 : 2048;
    g_dna_note = "brain fits this body";
}

// ---------------------------------------------------------------------------
// voice: ears (whisper) and mouths (piper), both local, both keyless
// ---------------------------------------------------------------------------

const std::string kWhisperExe = ConfigDir() + "voice\\whisper-cli.exe";
const std::string kWhisperModel = ConfigDir() + "voice\\ggml-base.bin";
const std::string kPiperExe = ConfigDir() + "voice\\piper\\piper.exe";
const std::string kPiperDir = ConfigDir() + "voice\\piper\\";

std::atomic<bool> g_voice_busy{false};
std::atomic<bool> g_speaking{false};        // true while piper audio plays

// the face: 0 standing by, 1 listening, 2 thinking, 3 speaking
extern HWND g_hwnd;
std::atomic<int> g_state{0};
void SetState(int s) {
    g_state.store(s);
    if (g_hwnd) PostMessageA(g_hwnd, WM_STATE, 0, 0);
}

bool FileExists(const std::string& p) {
    return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

struct VoiceEntry {
    std::string lang;
    std::string path;
};

std::vector<VoiceEntry> g_voices;

std::string AsciiLower(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

void ScanVoices() {
    if (!g_voices.empty()) return;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((kPiperDir + "*.onnx").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::string file = fd.cFileName;
        std::size_t us = file.find('_');
        std::string lang = (us == std::string::npos)
                               ? std::string("en")
                               : AsciiLower(file.substr(0, us));
        g_voices.push_back({lang.substr(0, 2), kPiperDir + file});
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

std::string VoiceLangFor(const std::string& s) {
    for (std::size_t i = 0; i + 1 < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        unsigned char n = static_cast<unsigned char>(s[i + 1]);
        bool cont = (n & 0xC0) == 0x80;
        if ((c == 0xD8 || c == 0xD9) && cont) return "ar";
        if (c == 0xD7 && cont) return "he";
        if ((c == 0xCE || c == 0xCF) && cont) return "el";
        if ((c == 0xD0 || c == 0xD1) && cont) return "ru";
        if (c == 0xE0 && cont) {
            if (n >= 0xA0 && n <= 0xA5) return "hi";
            if (n == 0xA6 || n == 0xA7) return "bn";
            if (n == 0xAE || n == 0xAF) return "ta";
            if (n == 0xB8 || n == 0xB9) return "th";
        }
        if (c == 0xE3 && n >= 0x80 && n <= 0x83) return "ja";
        if (c >= 0xE4 && c <= 0xEA) return "zh";
        if (((c == 0xED && n >= 0x80 && n <= 0x9F) || c == 0xEE || c == 0xEF))
            return "ko";
    }
    return "en";
}

std::string PickVoice(const std::string& text) {
    ScanVoices();
    if (g_voices.empty()) return "";
    std::string lang = VoiceLangFor(text);
    if (!g_main_voice.empty()) {
        std::string mp = kPiperDir + g_main_voice;
        if (FileExists(mp)) {
            for (const VoiceEntry& v : g_voices) {
                if (v.path == mp && v.lang == lang) return mp;
            }
        }
    }
    for (const VoiceEntry& v : g_voices) {
        if (v.lang == lang) return v.path;
    }
    for (const VoiceEntry& v : g_voices) {
        if (v.lang == "en") return v.path;
    }
    return g_voices[0].path;
}

bool VoiceReady() {
    ScanVoices();
    return FileExists(kWhisperExe) && FileExists(kWhisperModel) &&
           FileExists(kPiperExe) && !g_voices.empty();
}

// public voice bank, split by gender - a male name earns a male voice, a
// female name a female one. Chosen once at naming, remembered in soul.ini.
// All of these passed the whisper round-trip intelligibility test.
std::string PickRandomVoice(const std::string& gender) {
    static const char* kMale[] = {
        "en_GB-alan-medium.onnx",
        "en_US-ryan-high.onnx",
        "en_GB-northern_english_male-medium.onnx",
    };
    static const char* kFemale[] = {
        "en_US-lessac-medium.onnx",
        "en_US-amy-medium.onnx",
        "en_US-hfc_female-medium.onnx",
    };
    const char** bank = (gender == "male") ? kMale : kFemale;
    const int n = (gender == "male") ? 3 : 3;
    for (int i = 0; i < n; ++i) {
        std::string pick = bank[std::rand() % n];
        if (FileExists(kPiperDir + pick)) return pick;
    }
    return "";
}

std::string Trimmed(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\n' || s[a] == '\r' || s[a] == '\t' ||
                     s[a] == '.' || s[a] == ',' || s[a] == '!' || s[a] == '?' ||
                     s[a] == '"' || s[a] == '*' || s[a] == '#')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\n' || s[b - 1] == '\r' ||
                     s[b - 1] == '\t' || s[b - 1] == '.' || s[b - 1] == ',' ||
                     s[b - 1] == '!' || s[b - 1] == '?' || s[b - 1] == '"' ||
                     s[b - 1] == '*' || s[b - 1] == '#')) --b;
    return s.substr(a, b - a);
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string RunCapture(const std::string& cmd, const std::string& workdir,
                       const std::string* stdin_text) {
    std::string out;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE out_r = nullptr, out_w = nullptr, in_r = nullptr, in_w = nullptr;
    if (!CreatePipe(&out_r, &out_w, &sa, 0)) return "";
    SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);
    if (stdin_text) {
        if (!CreatePipe(&in_r, &in_w, &sa, 0)) {
            CloseHandle(out_r);
            CloseHandle(out_w);
            return "";
        }
        SetHandleInformation(in_w, HANDLE_FLAG_INHERIT, 0);
    }
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = out_w;
    si.hStdError = out_w;
    si.hStdInput = stdin_text ? in_r : GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    std::string mutable_cmd = cmd;
    BOOL created = CreateProcessA(nullptr, &mutable_cmd[0], nullptr, nullptr,
                                  TRUE, CREATE_NO_WINDOW, nullptr,
                                  workdir.empty() ? nullptr : workdir.c_str(),
                                  &si, &pi);
    CloseHandle(out_w);
    if (in_w) CloseHandle(in_w);
    if (!created) {
        CloseHandle(out_r);
        if (in_r) CloseHandle(in_r);
        return "";
    }
    if (stdin_text) {
        DWORD written = 0;
        WriteFile(in_w, stdin_text->data(), (DWORD)stdin_text->size(),
                  &written, nullptr);
        CloseHandle(in_w);
    }
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(out_r, buf, sizeof(buf), &n, nullptr) && n > 0) {
        out.append(buf, n);
    }
    WaitForSingleObject(pi.hProcess, 180000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(out_r);
    if (in_r) CloseHandle(in_r);
    return out;
}

bool Mci(const char* cmd) {
    return mciSendStringA(cmd, nullptr, 0, nullptr) == 0;
}

std::string RecordClip(const std::string& wav_path, bool announce = true,
                       int ms = kRecordMs) {
    if (announce) SetState(1);
    if (!Mci("open new type waveaudio alias hekarec")) return "mic open failed";
    if (!Mci("set hekarec time format ms bitspersample 16 channels 1 "
             "samplespersec 16000")) {
        Mci("close hekarec");
        return "mic format failed";
    }
    if (!Mci("record hekarec")) {
        Mci("close hekarec");
        return "mic record failed";
    }
    Sleep(ms);
    Mci("stop hekarec");
    std::string save = "save hekarec \"" + wav_path + "\"";
    bool ok = Mci(save.c_str());
    Mci("close hekarec");
    return ok ? "" : "mic save failed";
}

std::string TranscribeWith(const std::string& model, const std::string& wav_path) {
    std::string text = RunCapture(
        "\"" + kWhisperExe + "\" -m \"" + model + "\" -f \"" +
        wav_path + "\" -nt -np",
        kWhisperExe.substr(0, kWhisperExe.find_last_of("\\/") + 1), nullptr);
    return Trimmed(text);
}

std::string Transcribe(const std::string& wav_path) {
    return TranscribeWith(kWhisperModel, wav_path);
}

std::mutex g_speak_mutex;

void SpeakAs(const std::string& text, const char* wav_name) {
    std::lock_guard<std::mutex> guard(g_speak_mutex);
    std::string voice = PickVoice(text);
    if (voice.empty()) return;
    g_speaking.store(true);
    std::string tts_wav = ConfigDir() + wav_name;
    RunCapture(
        "\"" + kPiperExe + "\" --model \"" + voice +
        "\" --output_file \"" + tts_wav + "\"",
        kPiperExe.substr(0, kPiperExe.find_last_of("\\/") + 1),
        &text);
    SetState(3);
    PlaySoundA(tts_wav.c_str(), nullptr, SND_FILENAME | SND_SYNC);
    SetState(0);
    g_speaking.store(false);
}

void Speak(const std::string& text) {
    SpeakAs(text, "heka_reply.wav");
}

// ---------------------------------------------------------------------------
// the brain process
// ---------------------------------------------------------------------------

std::atomic<bool> g_regen_busy{false};

std::string RunQuick(const std::string& cmd) {
    return RunCapture(cmd, "", nullptr);
}

std::string HttpRequest(const wchar_t* verb, const wchar_t* endpoint,
                        const std::string& body) {
    std::string response;
    HINTERNET session = WinHttpOpen(L"Heka/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                    WINHTTP_NO_PROXY_NAME,
                                    WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    HINTERNET connection = WinHttpConnect(session, kHost, kPort, 0);
    if (!connection) {
        WinHttpCloseHandle(session);
        return "";
    }
    HINTERNET request = WinHttpOpenRequest(connection, verb, endpoint, nullptr,
                                           WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!request) {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return "";
    }
    BOOL ok;
    if (body.empty()) {
        ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    } else {
        const wchar_t* headers = L"Content-Type: application/json\r\n";
        ok = WinHttpSendRequest(request, headers, (DWORD)-1L,
                                (LPVOID)body.data(), (DWORD)body.size(),
                                (DWORD)body.size(), 0);
    }
    if (ok && WinHttpReceiveResponse(request, nullptr)) {
        char buffer[8192];
        DWORD bytes_read = 0;
        for (;;) {
            if (!WinHttpReadData(request, buffer, sizeof(buffer), &bytes_read) ||
                bytes_read == 0) {
                break;
            }
            response.append(buffer, bytes_read);
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return response;
}

bool BrainAlive() {
    std::string health = HttpRequest(L"GET", L"/health", "");
    return health.find("ok") != std::string::npos;
}

bool SpawnBrain() {
    if (g_server_path.empty()) return false;
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::string cmd = "\"" + g_server_path + "\" -m \"" + g_model +
                      "\" -c " + std::to_string(g_context) +
                      " --threads " + std::to_string(g_threads) +
                      " --port 8317";
    BOOL created = CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE,
                                  CREATE_NO_WINDOW, nullptr, BrainDir().c_str(),
                                  &si, &pi);
    if (!created) return false;
    SetPriorityClass(pi.hProcess, HIGH_PRIORITY_CLASS);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    for (int i = 0; i < 120; ++i) {
        Sleep(1000);
        if (BrainAlive()) return true;
    }
    return false;
}

bool EnsureBrain() {
    if (BrainAlive()) return true;
    bool expected = false;
    if (!g_regen_busy.compare_exchange_strong(expected, true)) return BrainAlive();
    bool ok = SpawnBrain();
    g_regen_busy = false;
    return ok;
}

void ShedWeight() {
    bool expected = false;
    if (!g_regen_busy.compare_exchange_strong(expected, true)) return;
    if (g_context > 2048) {
        RunQuick("taskkill /F /IM llama-server.exe");
        Sleep(1500);
        g_context = 2048;
        g_dna_note = "memory ran low - thinking depth reduced to survive";
        SpawnBrain();
    }
    g_regen_busy = false;
}

DWORD WINAPI WatchdogThread(LPVOID) {
    bool shed = false;
    for (;;) {
        Sleep(20000);
        if (!BrainAlive()) {
            g_dna_note = "brain lost - regenerating";
            bool expected = false;
            if (g_regen_busy.compare_exchange_strong(expected, true)) {
                if (!SpawnBrain()) {
                    WIN32_FIND_DATAA fd{};
                    HANDLE h = FindFirstFileA((BrainDir() + "*.gguf").c_str(), &fd);
                    if (h != INVALID_HANDLE_VALUE) {
                        std::string alt = BrainDir() + fd.cFileName;
                        FindClose(h);
                        if (alt != g_model) {
                            g_model = alt;
                            g_context = 2048;
                            SpawnBrain();
                        }
                    } else {
                        FindClose(h);
                    }
                }
                g_regen_busy = false;
            }
        }
        MEMORYSTATUSEX ms{};
        ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx(&ms);
        double avail = ms.ullAvailPhys / (1024.0 * 1024 * 1024);
        if (!shed && avail < 0.5) {
            shed = true;
            ShedWeight();
        }
    }
}

// ---------------------------------------------------------------------------
// conversation + intent protocol (the replacement for every slash command)
// ---------------------------------------------------------------------------

struct Message {
    std::string role;
    std::string content;
};
std::vector<Message> g_history;

std::string NowStringForBrain() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &t);
    char buf[96];
    std::strftime(buf, sizeof(buf), "%A, %Y-%m-%d, %H:%M", &local);
    return buf;
}

std::string PersonaPrompt() {
    std::string base;
    if (g_persona == "friend") {
        base = "Tone: a close friend - casual, warm, playful, a little "
               "sarcastic. No honorifics, no stiffness.";
    } else if (g_persona == "quiet") {
        base = "Tone: minimal and precise. Short spoken answers, no filler, "
               "no small talk. Respect shown through accuracy.";
    } else {
        base = "Tone: a modern butler - polite, sharp, quietly witty. You "
               "address the user as 'sir'.";
    }
    return base;
}

struct StockItem;
std::vector<StockItem> ReadStock();

std::string RegisterPrompt() {
    if (g_register == "formal") {
        return "Register: FORMAL. Use the strict, standard form of whatever "
               "language you answer in - Modern Standard Arabic, formal "
               "English, standard written form of any language. No slang, "
               "no dialect, no contractions.";
    }
    return "Register: CASUAL. Use the natural spoken register of whatever "
           "language you answer in - Egyptian colloquial for Arabic, easy "
           "contractions for English. Never stiff textbook phrasing.";
}

std::string BuildSystemPrompt() {
    return "You are " + g_name +
           ", a fully local AI assistant living on the user's own computer, "
           "communicated with BY VOICE ONLY. Everything you say is converted "
           "to speech and spoken aloud: keep replies SHORT and natural - 1 to "
           "3 sentences, no lists, no markdown, no emojis, never spell out "
           "symbols. You are offline-first: you never claim abilities you do "
           "not have, you never mention companies or other AIs, and you do "
           "not pretend to browse the web. " + PersonaPrompt() + " "
           "You speak every language you hear: always answer in the same "
           "language the user spoke, whatever it is. " + RegisterPrompt() + " "
           "The text you receive is a speech transcription and may "
           "contain recognition errors - interpret generously.\n"
           "\n"
           "INTENT PROTOCOL (replaces all typed commands). When the user "
           "asks you to change something about yourself, report on "
           "yourself, or do work for them, end your spoken reply with "
           "exactly one tag:\n"
           "[ACTION:rename:the new name] - they asked you to be called "
           "something else\n"
           "[ACTION:persona:butler] / [ACTION:persona:friend] / "
           "[ACTION:persona:quiet] - they want a different tone\n"
           "[ACTION:register:formal] / [ACTION:register:normal] - they asked "
           "you to talk formal/strict or normal/casual\n"
           "[ACTION:autostart:on] / [ACTION:autostart:off] - they want you "
           "to start (or not) with the PC\n"
           "[ACTION:scan] - they asked for a report on your body/machine\n"
           "[ACTION:brain] - they asked which brain/model you run\n"
           "[ACTION:help] - they asked what you can do\n"
           "[ACTION:hide] - they said goodbye, hide, see you, or are done\n"
           "[ACTION:note:the text] - they asked you to note/write down/"
           "remember something; [ACTION:note:read] - they asked what is "
           "noted\n"
           "[ACTION:task:add:the task] - add to the shared to-do list; "
           "[ACTION:task:list] - read the open tasks; [ACTION:task:done:2] - "
           "task number 2 is finished\n"
           "[ACTION:remind:minutes:the text] - they asked to be reminded in "
           "N minutes (convert spoken times like 'in an hour' to 60)\n"
           "[ACTION:handover:the text] - add a shift-handover note for the "
           "next shift; [ACTION:handover:read] - read today's handover\n"
           "You are also a shift organizer: notes, tasks, reminders and "
           "handover notes are your work tools. They are for staff work "
           "only - never ask for or store patient information, diagnoses, "
           "medications, or anything medical about a person.\n"
           + (ReadStock().empty()
                  ? std::string()
                  : std::string(
                        "This machine has a stock list (stock.csv), so you "
                        "are also its inventory keeper:\n"
                        "[ACTION:stock:the item name] - they asked if an "
                        "item is available or how many are left\n"
                        "[ACTION:stock:low] - they asked what is running "
                        "low\n"
                        "[ACTION:stock:order] - they asked you to prepare "
                        "the supplier order list of everything running low. "
                        "NEVER send, order, or contact anyone yourself - "
                        "preparing the list is as far as you go; a human "
                        "approves and sends it. The stock list holds "
                        "products and quantities only, never patient "
                        "information.\n")) +
           "[ACTION:sold:amount:what] - they reported a sale (" +
           "convert spoken numbers to digits)\n"
           "[ACTION:spent:amount:what] - they reported an expense\n"
           "[ACTION:money] - they asked how much money came in and went "
           "out today\n"
           "[ACTION:briefing] - they asked for the daily briefing: give me "
           "the day / how is today / brief me\n"
           "Waste tracking (kitchens, pharmacies, workshops - physical "
           "quantities only, never money values):\n"
           "[ACTION:waste_record:item|quantity|unit|reason] - they reported "
           "wasted/spoiled/thrown ingredients or food; convert spoken "
           "numbers to digits; unit is kg, g, liter, ml, or piece\n"
           "[ACTION:waste_today] - they asked what was wasted today\n"
           "[ACTION:waste_item_period:item|today or week or month] - how "
           "much of one item was wasted in a period\n"
           "[ACTION:waste_top_reason] - they asked the most common waste "
           "reason\n"
           "[ACTION:waste_report:today or week or month] - they asked for a "
           "waste summary\n"
           "Branch identity, production and suppliers (factories, branches):\n"
           "[ACTION:branch_setup:name] - first-time setup of this place's "
           "branch identity\n"
           "[ACTION:branch] - they asked which branch this is\n"
           "[ACTION:branch_rename:new name] - rename the branch\n"
           "[ACTION:branch_details] - identity, since when, local only\n"
           "[ACTION:branch_status] - counts of local records\n"
           "[ACTION:production_record:product|quantity|unit|good or "
           "rejected] - someone reported production output; only when "
           "told, never invented; unit is piece, kg, g, liter, or box\n"
           "[ACTION:production_today] - today's output\n"
           "[ACTION:production_item_period:product|today or week or month] "
           "- output of one product\n"
           "[ACTION:production_report:today or week or month] - per-product "
           "good/rejected totals\n"
           "[ACTION:production_shift_report:today or week or month] - which "
           "shift produced more\n"
           "[ACTION:supplier_add:name|note] - add a supplier (note "
           "optional, business description only)\n"
           "[ACTION:supplier_update:id or name|new name] - rename a "
           "supplier\n"
           "[ACTION:supplier_deactivate:id or name] - deactivate a "
           "supplier\n"
           "[ACTION:supplier_list] - active suppliers\n"
           "[ACTION:supplier_find:id or name] - one supplier's details\n"
           "Appointments (dates must be concrete YYYY-MM-DD - resolve "
           "'tomorrow' and weekday names yourself from the current date; "
           "never guess an ambiguous date):\n"
           "[ACTION:appointment_add:event|date|time|duration|note] - new "
           "appointment; time is HH:MM 24-hour; duration in minutes, use "
           "30 when unknown; note optional\n"
           "[ACTION:appointment_today] - today's appointments in order\n"
           "[ACTION:appointment_upcoming:week or month or all] - what is "
           "coming\n"
           "[ACTION:appointment_find:id or event] - one appointment's "
           "details and status\n"
           "[ACTION:appointment_cancel:id or event] / "
           "[ACTION:appointment_complete:id or event] - change status, "
           "never erase history\n"
           "Customers (business descriptions only in notes - never phone "
           "numbers, addresses, payment or personal data):\n"
           "[ACTION:customer_add:name|note] / [ACTION:customer_update:id or "
           "name|new name] / [ACTION:customer_deactivate:id or name] / "
           "[ACTION:customer_list] / [ACTION:customer_find:id or name]\n"
           "Reports:\n"
           "[ACTION:weekly_report:week] - this week so far\n"
           "[ACTION:weekly_report:previous] - the previous full week\n"
           "[ACTION:weekly_report:custom|startDate|endDate] - a custom "
           "range, dates as YYYY-MM-DD\n"
           "Never write a tag in normal conversation. If the request is just "
           "talk, answer normally with no tag.\n"
           "\n"
           "Current date and time: " + NowStringForBrain() +
           "\nYour body: " + DnaText(ScanDna()) +
           "\nBrain: " + g_model + " (context " + std::to_string(g_context) + ")";
}

std::string EscapeJson(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (unsigned char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

std::string JsonToString(const std::string& json, std::size_t start) {
    std::string out;
    for (std::size_t i = start; i < json.size(); ++i) {
        char c = json[i];
        if (c != '\\') {
            if (c == '"') break;
            out += c;
            continue;
        }
        if (++i >= json.size()) break;
        char e = json[i];
        switch (e) {
            case '"':  out += '"';  break;
            case '\\': out += '\\'; break;
            case 'n':  out += '\n'; break;
            case 'r':  out += '\r'; break;
            case 't':  out += '\t'; break;
            case 'u': {
                if (i + 4 >= json.size()) return out;
                unsigned int cp = 0;
                for (int k = 1; k <= 4; ++k) {
                    char h = json[i + k];
                    cp <<= 4;
                    if (h >= '0' && h <= '9')      cp |= static_cast<unsigned>(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= static_cast<unsigned>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= static_cast<unsigned>(h - 'A' + 10);
                    else return out;
                }
                i += 4;
                if (cp < 0x80) {
                    out += static_cast<char>(cp);
                } else if (cp < 0x800) {
                    out += static_cast<char>(0xC0 | (cp >> 6));
                    out += static_cast<char>(0x80 | (cp & 0x3F));
                } else {
                    out += static_cast<char>(0xE0 | (cp >> 12));
                    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (cp & 0x3F));
                }
                break;
            }
            default: out += e; break;
        }
    }
    return out;
}

std::string ExtractContent(const std::string& response) {
    const std::string key = "\"content\":\"";
    std::size_t pos = response.find(key);
    if (pos == std::string::npos) return "";
    return JsonToString(response, pos + key.size());
}

// ---------------------------------------------------------------------------
// shift organizer: voice notes, shared task list, reminders, handover file.
// Plain text files next to the exe. Nothing leaves the machine. Staff work
// only - never patient information.
// ---------------------------------------------------------------------------

void ShowBalloon(const std::string& text);
std::string GenderFromName(const std::string& name);
int ConfirmByVoice(const std::string& readback);

std::string SanitizeLine(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == '\n' || c == '\r' || c == '|') out += ' ';
        else out += c;
    }
    std::string t = Trimmed(out);
    if (t.size() > 200) t = t.substr(0, 200);
    return t;
}

std::string TodayStamp() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &t);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &local);
    return buf;
}

std::string ClockStamp() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &t);
    char buf[24];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &local);
    return buf;
}

void AppendLine(const std::string& path, const std::string& line) {
    std::ofstream out(path, std::ios::binary | std::ios::app);
    out << line << "\n";
}

bool AppendVerified(const std::string& path, const std::string& line) {
    std::ofstream out(path, std::ios::binary | std::ios::app);
    out << line << "\n";
    return out.good();
}

std::string NotesPath() { return ConfigDir() + "heka_notes.txt"; }
std::string TasksPath() { return ConfigDir() + "heka_tasks.txt"; }
std::string RemindersPath() { return ConfigDir() + "heka_reminders.txt"; }

std::vector<std::string> FileLines(const std::string& path) {
    std::vector<std::string> lines;
    std::istringstream ss(ReadFileText(path));
    std::string line;
    while (std::getline(ss, line)) {
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

std::string HandoverPath() {
    return ConfigDir() + "handover_" + TodayStamp() + ".txt";
}

// ---------------------------------------------------------------------------
// inventory pack: if a stock.csv exists next to the exe, Heka keeps stock.
// lines: name,quantity[,minimum]  e.g.  Paracetamol 500mg,12,5
// ---------------------------------------------------------------------------

struct StockItem {
    std::string name;
    int qty = 0;
    int min_qty = 5;
};

std::string StockPath() { return ConfigDir() + "stock.csv"; }

std::vector<StockItem> ReadStock() {
    std::vector<StockItem> items;
    for (const std::string& line : FileLines(StockPath())) {
        std::size_t c1 = line.find(',');
        if (c1 == std::string::npos) continue;
        StockItem item;
        item.name = Trimmed(line.substr(0, c1));
        std::string rest = line.substr(c1 + 1);
        std::size_t c2 = rest.find(',');
        try {
            item.qty = std::stoi(Trimmed(c2 == std::string::npos
                                             ? rest
                                             : rest.substr(0, c2)));
            if (c2 != std::string::npos) {
                item.min_qty = std::stoi(Trimmed(rest.substr(c2 + 1)));
            }
        } catch (...) {
            continue;
        }
        if (!item.name.empty() && item.min_qty < 1) item.min_qty = 1;
        if (!item.name.empty()) items.push_back(item);
    }
    return items;
}

// marks the Nth open task (1-based) as done; shared by voice and the board.
// who = the worker's name when the tick came from their link (supervisor eyes)
bool MarkTaskDone(int target, const std::string& who = "") {
    if (target < 1) return false;
    std::vector<std::string> lines = FileLines(TasksPath());
    int seen = 0;
    bool hit = false;
    std::string out;
    for (const std::string& line : lines) {
        if (!hit && line.rfind("0|", 0) == 0) {
            ++seen;
            if (seen == target) {
                out += "1|" + line.substr(2) +
                       (who.empty() ? "" : " (by " + who + ")") + "\n";
                hit = true;
                continue;
            }
        }
        out += line + "\n";
    }
    if (!hit) return false;
    WriteFileText(TasksPath(), out);
    return true;
}

// ---------------------------------------------------------------------------
// money log: spoken sales and expenses, one CSV per month, and the owner's
// daily briefing. Files only, offline, numbers the owner can verify.
// ---------------------------------------------------------------------------

std::string MoneyPath() {
    return ConfigDir() + "money_" + TodayStamp().substr(0, 7) + ".csv";
}

void TodayMoney(int* cash_in, int* cash_out, int* entries) {
    *cash_in = 0;
    *cash_out = 0;
    *entries = 0;
    std::string today = TodayStamp();
    for (const std::string& line : FileLines(MoneyPath())) {
        if (line.rfind(today, 0) != 0) continue;
        std::size_t c1 = line.find(',');
        if (c1 == std::string::npos) continue;
        std::size_t c2 = line.find(',', c1 + 1);
        if (c2 == std::string::npos) continue;
        std::size_t c3 = line.find(',', c2 + 1);
        if (c3 == std::string::npos) continue;
        std::string dir = line.substr(c1 + 1, c2 - c1 - 1);
        int amount = 0;
        try {
            amount = std::stoi(Trimmed(line.substr(c2 + 1, c3 - c2 - 1)));
        } catch (...) {
            continue;
        }
        if (dir == "in") *cash_in += amount;
        else if (dir == "out") *cash_out += amount;
        else continue;
        ++(*entries);
    }
}

int CountLowStock() {
    int count = 0;
    for (const StockItem& item : ReadStock()) {
        if (item.qty <= item.min_qty) ++count;
    }
    return count;
}

// the owner's daily briefing, spoken in one breath
std::string DayBriefing() {
    std::string s = "Here is the day. ";
    std::vector<std::string> open;
    for (const std::string& line : FileLines(TasksPath())) {
        if (line.rfind("0|", 0) == 0) open.push_back(line.substr(2));
    }
    if (open.empty()) {
        s += "No open tasks. ";
    } else {
        s += std::to_string(open.size()) + " open tasks, starting with " +
             open[0] + ". ";
    }
    int cash_in = 0;
    int cash_out = 0;
    int entries = 0;
    TodayMoney(&cash_in, &cash_out, &entries);
    if (entries > 0) {
        s += "Money today: " + std::to_string(cash_in) + " in, " +
             std::to_string(cash_out) + " out. ";
    }
    int low = CountLowStock();
    if (low > 0) {
        s += std::to_string(low) + " items are running low - say what is "
             "running low to hear them. ";
    }
    int upcoming = 0;
    std::time_t now = std::time(nullptr);
    std::string next_reminder;
    for (const std::string& line : FileLines(RemindersPath())) {
        std::size_t bar = line.find('|');
        if (bar == std::string::npos) continue;
        long long due = -1;
        try {
            due = std::stoll(line.substr(0, bar));
        } catch (...) {
            continue;
        }
        if (due <= static_cast<long long>(now)) continue;
        ++upcoming;
        if (next_reminder.empty())
            next_reminder = line.substr(bar + 1);
    }
    if (upcoming > 0) {
        s += std::to_string(upcoming) + " reminders coming, next: " +
             next_reminder + ". ";
    }
    std::vector<std::string> handover = FileLines(HandoverPath());
    if (!handover.empty()) {
        s += "Today's handover has " + std::to_string(handover.size()) +
             " notes. ";
    }
    return s;
}

// ---------------------------------------------------------------------------
// waste & loss tracking (Feature 001): spoken, confirmed, CSV, read-only on
// the board. Physical quantities only - never money, never stock deductions.
// ---------------------------------------------------------------------------

std::string WastePath() { return ConfigDir() + "waste_log.csv"; }

std::string WasteStamp() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &t);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &local);
    return buf;
}

std::string ShiftFromClock() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &t);
    if (local.tm_hour < 12) return "morning";
    if (local.tm_hour < 19) return "evening";
    return "night";
}

std::string NumText(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.10g", v);
    return buf;
}

struct WasteEntry {
    std::string ts;
    std::string item;
    double qty = 0;
    std::string unit;
    std::string reason;
    std::string shift;
};

std::time_t WasteDate(const std::string& ts) {
    int y = 0;
    int m = 0;
    int d = 0;
    if (std::sscanf(ts.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return 0;
    std::tm t{};
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d;
    return std::mktime(&t);
}

std::vector<WasteEntry> ReadWaste() {
    std::vector<WasteEntry> entries;
    for (const std::string& line : FileLines(WastePath())) {
        std::size_t c1 = line.find(',');
        if (c1 == std::string::npos) continue;
        std::size_t c2 = line.find(',', c1 + 1);
        if (c2 == std::string::npos) continue;
        std::size_t c3 = line.find(',', c2 + 1);
        if (c3 == std::string::npos) continue;
        std::size_t c5 = line.rfind(',');
        if (c5 == std::string::npos || c5 <= c3) continue;
        WasteEntry e;
        e.ts = line.substr(0, c1);
        e.item = line.substr(c1 + 1, c2 - c1 - 1);
        try {
            e.qty = std::stod(line.substr(c2 + 1, c3 - c2 - 1));
        } catch (...) {
            continue;
        }
        e.unit = line.substr(c3 + 1, c5 - c3 - 1);
        std::size_t c4 = line.find(',', c3 + 1);
        e.reason = (c4 == std::string::npos || c4 >= c5)
                       ? line.substr(c3 + 1, c5 - c3 - 1)
                       : line.substr(c4 + 1, c5 - c4 - 1);
        e.shift = line.substr(c5 + 1);
        if (e.item.empty() || e.qty <= 0) continue;
        entries.push_back(e);
    }
    return entries;
}

std::vector<WasteEntry> WasteInPeriod(const std::vector<WasteEntry>& all,
                                      const std::string& period) {
    if (period == "all") return all;
    std::time_t now = std::time(nullptr);
    std::time_t cutoff = 0;
    if (period == "week") cutoff = now - 6 * 86400;
    else if (period == "month") cutoff = now - 29 * 86400;
    else cutoff = now - 86400;  // today: from yesterday midnight-ish
    std::vector<WasteEntry> out;
    for (const WasteEntry& e : all) {
        std::time_t d = WasteDate(e.ts);
        if (period == "today") {
            if (e.ts.rfind(TodayStamp(), 0) == 0) out.push_back(e);
        } else if (d >= cutoff) {
            out.push_back(e);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Batch 002: branch identity (002), production tracking (003), supplier
// records (004). All offline, plain CSV, voice-confirmed, board read-only.
// ---------------------------------------------------------------------------

std::string BranchPath() { return ConfigDir() + "branch_profile.csv"; }

bool ReadBranch(std::string* id, std::string* name, std::string* created) {
    std::string line = Trimmed(ReadFileText(BranchPath()));
    if (line.empty()) return false;
    std::size_t c1 = line.find(',');
    if (c1 == std::string::npos) return false;
    std::size_t c2 = line.find(',', c1 + 1);
    *id = line.substr(0, c1);
    *name = (c2 == std::string::npos) ? line.substr(c1 + 1)
                                      : line.substr(c1 + 1, c2 - c1 - 1);
    *created = (c2 == std::string::npos) ? "" : line.substr(c2 + 1);
    return !id->empty();
}

std::string BranchId() {
    std::string id;
    std::string name;
    std::string created;
    ReadBranch(&id, &name, &created);
    return id;
}

std::string BranchColumn() {
    std::string id = BranchId();
    return id.empty() ? "unknown" : id;
}

std::string NewId(const char* prefix) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%s-%04X", prefix,
                  std::rand() % 0xFFFF);
    return buf;
}

std::vector<std::string> CsvSplit(const std::string& line) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (;;) {
        std::size_t c = line.find(',', start);
        parts.push_back(c == std::string::npos
                            ? line.substr(start)
                            : line.substr(start, c - start));
        if (c == std::string::npos) break;
        start = c + 1;
    }
    return parts;
}

std::string CsvSafe(std::string s) {
    for (char& c : s) {
        if (c == ',') c = ' ';
    }
    return s;
}

std::string ProductionPath() {
    return ConfigDir() + "production_log.csv";
}

struct ProductionEntry {
    std::string ts;
    std::string branch;
    std::string product;
    double qty = 0;
    std::string unit;
    std::string quality;
    std::string shift;
};

std::vector<ProductionEntry> ReadProduction() {
    std::vector<ProductionEntry> entries;
    for (const std::string& line : FileLines(ProductionPath())) {
        std::vector<std::string> p = CsvSplit(line);
        if (p.size() < 7) continue;
        ProductionEntry e;
        e.ts = p[0];
        e.branch = p[1];
        e.product = p[2];
        try {
            e.qty = std::stod(p[3]);
        } catch (...) {
            continue;
        }
        e.unit = p[4];
        e.quality = p[5];
        e.shift = p[6];
        if (e.product.empty() || e.qty <= 0) continue;
        entries.push_back(e);
    }
    return entries;
}

std::string SupplierPath() { return ConfigDir() + "supplier_log.csv"; }

struct SupplierEvent {
    std::string ts;
    std::string branch;
    std::string event;
    std::string id;
    std::string name;
    std::string note;
};

std::vector<SupplierEvent> ReadSupplierEvents(const std::string& path) {
    std::vector<SupplierEvent> events;
    for (const std::string& line : FileLines(path)) {
        std::vector<std::string> p = CsvSplit(line);
        if (p.size() < 6) continue;
        SupplierEvent e;
        e.ts = p[0];
        e.branch = p[1];
        e.event = p[2];
        e.id = p[3];
        e.name = p[4];
        e.note = p[5];
        events.push_back(e);
    }
    return events;
}

// generic event-history party log: suppliers (004), customers (006)
struct PartyState {
    std::string id;
    std::string name;
    std::string note;
    std::string status = "active";
    std::string added;
};

std::vector<PartyState> ResolvePartyLog(const std::string& path) {
    std::vector<PartyState> states;
    for (const SupplierEvent& e : ReadSupplierEvents(path)) {
        PartyState* s = nullptr;
        for (PartyState& st : states) {
            if (st.id == e.id) {
                s = &st;
                break;
            }
        }
        if (e.event == "ADD" && !s) {
            PartyState n;
            n.id = e.id;
            n.name = e.name;
            n.note = e.note;
            n.added = e.ts;
            states.push_back(n);
            continue;
        }
        if (!s) continue;
        if (e.event == "UPDATE") {
            if (!e.name.empty()) s->name = e.name;
            if (!e.note.empty()) s->note = e.note;
        } else if (e.event == "DEACTIVATE") {
            s->status = "inactive";
        }
    }
    return states;
}

bool PartyIdTaken(const std::string& path, const std::string& id) {
    for (const SupplierEvent& e : ReadSupplierEvents(path)) {
        if (e.id == id) return true;
    }
    return false;
}

std::string FreshPartyId(const std::string& path, const char* prefix) {
    for (int attempt = 0; attempt < 64; ++attempt) {
        std::string id = NewId(prefix);
        if (!PartyIdTaken(path, id)) return id;
    }
    return NewId(prefix);
}

using SupplierState = PartyState;

std::vector<SupplierState> ResolveSuppliers() {
    return ResolvePartyLog(SupplierPath());
}

std::string FreshSupplierId() {
    return FreshPartyId(SupplierPath(), "SUP");
}

std::string CustomerPath() { return ConfigDir() + "customer_log.csv"; }

std::vector<PartyState> ResolveCustomers() {
    return ResolvePartyLog(CustomerPath());
}

std::string FreshCustomerId() {
    return FreshPartyId(CustomerPath(), "CUS");
}

// ---------------------------------------------------------------------------
// appointments (005): event history ADD/CANCEL/COMPLETE, resolved like the
// party logs. Dates YYYY-MM-DD, times HH:MM 24h, confirmed by voice.
// ---------------------------------------------------------------------------

std::string AppointmentPath() { return ConfigDir() + "appointments.csv"; }

struct AppointmentState {
    std::string id;
    std::string event;
    std::string branch = "unknown";
    std::string date;
    std::string time;
    int duration = 30;
    std::string note;
    std::string status = "ACTIVE";
    std::string added;
};

std::vector<AppointmentState> ResolveAppointments() {
    std::vector<AppointmentState> states;
    for (const std::string& line : FileLines(AppointmentPath())) {
        std::vector<std::string> p = CsvSplit(line);
        AppointmentState* s = nullptr;
        for (AppointmentState& st : states) {
            if (st.id == p[1]) {
                s = &st;
                break;
            }
        }
        if (p[2] == "ADD" && !s) {
            AppointmentState n;
            n.id = p[1];
            n.event = p[3];
            std::size_t off = 4;
            if (p.size() >= 9) {
                n.branch = p[off++];
            }
            if (p.size() < off + 5) continue;
            n.date = p[off];
            n.time = p[off + 1];
            try {
                n.duration = std::stoi(p[off + 2]);
            } catch (...) {
                n.duration = 30;
            }
            n.note = p[off + 3];
            n.status = p[off + 4];
            n.added = p[0];
            states.push_back(n);
        } else if (s) {
            if (p[2] == "CANCEL") s->status = "CANCELLED";
            else if (p[2] == "COMPLETE") s->status = "COMPLETED";
        }
    }
    return states;
}

bool ValidDateText(const std::string& d) {
    if (d.size() != 10) return false;
    int y = 0;
    int m = 0;
    int day = 0;
    if (std::sscanf(d.c_str(), "%d-%d-%d", &y, &m, &day) != 3) return false;
    if (m < 1 || m > 12 || day < 1 || day > 31) return false;
    std::time_t t = WasteDate(d);
    if (t == 0) return false;
    std::tm l{};
    localtime_s(&l, &t);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &l);
    return d == buf;
}

bool ValidTimeText(const std::string& t) {
    if (t.size() != 5) return false;
    int h = 0;
    int m = 0;
    if (std::sscanf(t.c_str(), "%d:%d", &h, &m) != 2) return false;
    return h >= 0 && h <= 23 && m >= 0 && m <= 59;
}

std::time_t AppointmentWhen(const AppointmentState& a) {
    int h = 0;
    int m = 0;
    std::sscanf(a.time.c_str(), "%d:%d", &h, &m);
    return WasteDate(a.date) + h * 3600 + m * 60;
}

std::time_t MondayOfWeek() {
    std::time_t now = std::time(nullptr);
    std::tm l{};
    localtime_s(&l, &now);
    int back = (l.tm_wday + 6) % 7;
    std::tm mon = l;
    mon.tm_hour = 0;
    mon.tm_min = 0;
    mon.tm_sec = 0;
    mon.tm_mday -= back;
    return std::mktime(&mon);
}

// ---------------------------------------------------------------------------
// weekly spoken report (007): aggregates the records Heka already keeps.
// Never invents figures; missing data is spoken as missing, never as zero.
// ---------------------------------------------------------------------------

void MoneyInRange(std::time_t start, std::time_t end, double* cash_in,
                  double* cash_out, int* entries) {
    *cash_in = 0;
    *cash_out = 0;
    *entries = 0;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((ConfigDir() + "money_*.csv").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        for (const std::string& line :
             FileLines(ConfigDir() + fd.cFileName)) {
            if (line.size() < 11) continue;
            std::time_t t = WasteDate(line.substr(0, 10));
            if (t < start || t > end) continue;
            std::size_t c1 = line.find(',');
            if (c1 == std::string::npos) continue;
            std::size_t c2 = line.find(',', c1 + 1);
            if (c2 == std::string::npos) continue;
            std::size_t c3 = line.find(',', c2 + 1);
            if (c3 == std::string::npos) continue;
            double amount = 0;
            try {
                amount = std::stod(line.substr(c2 + 1, c3 - c2 - 1));
            } catch (...) {
                continue;
            }
            if (line.substr(c1 + 1, c2 - c1 - 1) == "in") *cash_in += amount;
            else *cash_out += amount;
            ++(*entries);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

bool InRange(const std::string& ts, std::time_t start, std::time_t end) {
    std::time_t t = WasteDate(ts.substr(0, 10));
    return t >= start && t <= end;
}

std::string WeeklySpokenReport(std::time_t start, std::time_t end,
                               const std::string& label) {
    std::string s = "The report for " + label + ". ";
    std::vector<std::string> tasks = FileLines(TasksPath());
    if (tasks.empty()) {
        s += "Tasks: no recorded tasks. ";
    } else {
        int done = 0;
        int open = 0;
        for (const std::string& line : tasks) {
            if (line.rfind("0|", 0) == 0) ++open;
            else if (line.rfind("1|", 0) == 0) ++done;
        }
        s += "Tasks: " + std::to_string(done) + " done, " +
             std::to_string(open) + " still open. ";
    }
    double cash_in = 0;
    double cash_out = 0;
    int money_entries = 0;
    MoneyInRange(start, end, &cash_in, &cash_out, &money_entries);
    if (money_entries == 0) {
        s += "Money: no recorded money. ";
    } else {
        s += "Money: " + NumText(cash_in) + " in, " + NumText(cash_out) +
             " out, net " + NumText(cash_in - cash_out) + ". ";
    }
    std::vector<WasteEntry> waste_all = ReadWaste();
    std::vector<WasteEntry> waste;
    for (const WasteEntry& e : waste_all) {
        if (InRange(e.ts, start, end)) waste.push_back(e);
    }
    if (waste.empty()) {
        s += "Waste: no recorded waste. ";
    } else {
        std::vector<std::string> reasons;
        std::vector<int> counts;
        for (const WasteEntry& e : waste) {
            bool found = false;
            for (std::size_t i = 0; i < reasons.size(); ++i) {
                if (Lower(reasons[i]) == Lower(e.reason)) {
                    ++counts[i];
                    found = true;
                    break;
                }
            }
            if (!found) {
                reasons.push_back(e.reason);
                counts.push_back(1);
            }
        }
        std::size_t best = 0;
        for (std::size_t i = 1; i < reasons.size(); ++i) {
            if (counts[i] > counts[best]) best = i;
        }
        s += "Waste: " + std::to_string(waste.size()) + " records, most "
             "commonly because of " + reasons[best] + ". ";
    }
    std::vector<ProductionEntry> prod_all = ReadProduction();
    double good = 0;
    double rejected = 0;
    int prod_count = 0;
    for (const ProductionEntry& e : prod_all) {
        if (!InRange(e.ts, start, end)) continue;
        ++prod_count;
        if (e.quality == "good") good += e.qty;
        else rejected += e.qty;
    }
    if (prod_count == 0) {
        s += "Production: no recorded production. ";
    } else {
        s += "Production: " + NumText(good) + " good, " + NumText(rejected) +
             " rejected. ";
    }
    int active_suppliers = 0;
    for (const PartyState& p : ResolveSuppliers()) {
        if (p.status == "active") ++active_suppliers;
    }
    s += "Suppliers: " +
         (active_suppliers
              ? std::to_string(active_suppliers) + " active."
              : std::string("none active."));
    int active_customers = 0;
    for (const PartyState& p : ResolveCustomers()) {
        if (p.status == "active") ++active_customers;
    }
    s += " Customers: " +
         (active_customers ? std::to_string(active_customers) + " active."
                           : std::string("none active."));
    int completed = 0;
    int cancelled = 0;
    int upcoming = 0;
    std::time_t now = std::time(nullptr);
    for (const AppointmentState& a : ResolveAppointments()) {
        if (a.status == "COMPLETED" && InRange(a.date, start, end)) ++completed;
        else if (a.status == "CANCELLED" && InRange(a.date, start, end)) ++cancelled;
        else if (a.status == "ACTIVE" && AppointmentWhen(a) >= now) ++upcoming;
    }
    if (completed || cancelled || upcoming) {
        s += " Appointments: " + std::to_string(completed) + " completed, " +
             std::to_string(cancelled) + " cancelled, " +
             std::to_string(upcoming) + " upcoming.";
    } else {
        s += " Appointments: none recorded.";
    }
    return s;
}

// checks due reminders every few seconds and speaks them out loud
// ---------------------------------------------------------------------------
// automatic daily backup: every data file copied to backup\<date>\ at boot.
// The owner trusts Heka with business records; losing them is losing him.
// ---------------------------------------------------------------------------

void BackupOne(const std::string& dir, const std::string& name) {
    std::string src = ConfigDir() + name;
    std::string data = ReadFileText(src);
    if (data.empty()) return;
    WriteFileText(dir + name, data);
}

bool g_backup_missed = false;   // a business file could not reach today's backup

void DailyBackup() {
    std::string root = ConfigDir() + "backup";
    CreateDirectoryA(root.c_str(), nullptr);
    std::string dir = root + "\\" + TodayStamp();
    CreateDirectoryA(dir.c_str(), nullptr);
    BackupOne(dir, "soul.ini");
    BackupOne(dir, "brand.ini");
    std::string logo = ConfigValue(ReadFileText(ConfigDir() + "brand.ini"), "logo");
    if (!logo.empty()) {
        logo = SanitizeLine(logo);
        std::string data = ReadFileText(ConfigDir() + logo);
        if (!data.empty()) {   // no logo on disk is quiet; the board already says "no logo"
            std::string dst = dir + logo;
            WriteFileText(dst, data);
            if (ReadFileText(dst) != data) {
                g_backup_missed = true;   // never claim a complete backup
            }
        }
    }
    BackupOne(dir, "stock.csv");
    BackupOne(dir, "heka_notes.txt");
    BackupOne(dir, "heka_tasks.txt");
    BackupOne(dir, "heka_reminders.txt");
    BackupOne(dir, "waste_log.csv");
    BackupOne(dir, "branch_profile.csv");
    BackupOne(dir, "production_log.csv");
    BackupOne(dir, "supplier_log.csv");
    BackupOne(dir, "appointments.csv");
    BackupOne(dir, "customer_log.csv");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((ConfigDir() + "handover_*.txt").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            BackupOne(dir, fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    h = FindFirstFileA((ConfigDir() + "money_*.csv").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            BackupOne(dir, fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    h = FindFirstFileA((ConfigDir() + "order_*.txt").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::string src = ConfigDir() + fd.cFileName;
            std::string data = ReadFileText(src);
            if (data.empty()) continue;   // nothing to copy is not a failure
            std::string dst = dir + fd.cFileName;
            WriteFileText(dst, data);
            if (ReadFileText(dst) != data) {
                g_backup_missed = true;   // never claim a complete backup
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}

DWORD WINAPI ReminderThread(LPVOID) {
    for (;;) {
        Sleep(4000);
        std::vector<std::string> lines = FileLines(RemindersPath());
        if (lines.empty()) continue;
        std::time_t now = std::time(nullptr);
        std::string keep;
        bool changed = false;
        for (const std::string& line : lines) {
            std::size_t bar = line.find('|');
            if (bar == std::string::npos) continue;
            long long due = -1;
            try {
                due = std::stoll(line.substr(0, bar));
            } catch (...) {
                continue;
            }
            std::string text = line.substr(bar + 1);
            if (due <= static_cast<long long>(now)) {
                SpeakAs("Reminder: " + text, "heka_reminder.wav");
                ShowBalloon("Reminder: " + text);
                changed = true;
            } else {
                keep += line + "\n";
            }
        }
        if (changed) WriteFileText(RemindersPath(), keep);
    }
}

// ---------------------------------------------------------------------------
// the LAN board: every phone on the shop's own Wi-Fi is a window onto the
// work. Read-only plus ticking a task done — the voice stays the only door
// for adding things. Answers only on the local network; nothing leaves it.
// brand.ini (name, color, logo) dresses the board as the client's own.
// ---------------------------------------------------------------------------

struct Brand {
    std::string name = "Heka";
    std::string color = "#D6AD55";
    std::string logo;
};

Brand LoadBrand() {
    Brand b;
    std::string raw = ReadFileText(ConfigDir() + "brand.ini");
    std::string name = ConfigValue(raw, "name");
    if (!name.empty()) b.name = SanitizeLine(name);
    std::string color = ConfigValue(raw, "color");
    if (color.size() == 7 && color[0] == '#') {
        bool ok = true;
        for (std::size_t i = 1; i < color.size(); ++i) {
            if (!std::isxdigit(static_cast<unsigned char>(color[i]))) ok = false;
        }
        if (ok) b.color = color;
    }
    std::string logo = ConfigValue(raw, "logo");
    if (!logo.empty()) b.logo = SanitizeLine(logo);
    return b;
}

std::string HtmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;";  break;
            default:   out += c;
        }
    }
    return out;
}

std::string QueryParam(const std::string& query, const std::string& key) {
    std::size_t start = 0;
    for (;;) {
        std::size_t amp = query.find('&', start);
        std::string part = query.substr(
            start, amp == std::string::npos ? std::string::npos : amp - start);
        if (part.rfind(key + "=", 0) == 0) {
            std::string v = part.substr(key.size() + 1);
            std::string out;
            for (std::size_t i = 0; i < v.size(); ++i) {
                if (v[i] == '%' && i + 2 < v.size()) {
                    out += static_cast<char>(
                        std::strtol(v.substr(i + 1, 2).c_str(), nullptr, 16));
                    i += 2;
                } else if (v[i] == '+') {
                    out += ' ';
                } else {
                    out += v[i];
                }
            }
            return out;
        }
        if (amp == std::string::npos) return "";
        start = amp + 1;
    }
}

std::string BoardPage(const std::string& who) {
    Brand brand = LoadBrand();
    std::string who_q;
    for (char c : who) who_q += (c == ' ') ? "%20" : std::string(1, c);
    std::string page;
    page += "<!DOCTYPE html><html><head><meta charset=\"utf-8\">";
    page += "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">";
    page += "<title>" + HtmlEscape(brand.name) + "</title><style>";
    page += ":root{--accent:" + brand.color + "}";
    page += "body{background:#080B12;color:#E9EDF5;font-family:Segoe UI,sans-serif;margin:0;padding:16px;max-width:640px;margin-inline:auto}";
    page += "h1{color:var(--accent);font-size:22px;margin:8px 0 2px}h2{color:#36D6CB;font-size:15px;margin:18px 0 6px;letter-spacing:1px;text-transform:uppercase}";
    page += ".card{background:#101722;border:1px solid #1d2a3d;border-radius:10px;padding:10px 12px;margin:6px 0}";
    page += ".muted{color:#8491A3;font-size:13px}a{color:var(--accent);text-decoration:none}";
    page += "img.logo{height:56px;max-width:180px;object-fit:contain;display:block;margin-bottom:8px}";
    page += "</style></head><body>";
    if (!brand.logo.empty())
        page += "<img class=\"logo\" src=\"/logo\" alt=\"\">";
    page += "<h1>" + HtmlEscape(brand.name) + "</h1><div class=\"muted\">" +
            HtmlEscape(TodayStamp()) + " &middot; the board of the work" +
            (who.empty() ? "" : " &middot; " + HtmlEscape(who)) + "</div>";

    page += "<h2>Open tasks</h2>";
    int n = 0;
    for (const std::string& line : FileLines(TasksPath())) {
        if (line.rfind("0|", 0) != 0) continue;
        ++n;
        page += "<div class=\"card\">" + std::to_string(n) + ". " +
                HtmlEscape(line.substr(2)) + " &nbsp;<a href=\"/done?n=" +
                std::to_string(n) +
                (who_q.empty() ? "" : "&who=" + who_q) + "\">done</a></div>";
    }
    if (n == 0) page += "<div class=\"card muted\">Nothing open.</div>";

    page += "<h2>Reminders</h2>";
    {
        std::time_t now = std::time(nullptr);
        int count = 0;
        for (const std::string& line : FileLines(RemindersPath())) {
            std::size_t bar = line.find('|');
            if (bar == std::string::npos) continue;
            long long due = -1;
            try {
                due = std::stoll(line.substr(0, bar));
            } catch (...) {
                continue;
            }
            if (due <= static_cast<long long>(now)) continue;
            std::tm local{};
            std::time_t t = static_cast<std::time_t>(due);
            localtime_s(&local, &t);
            char when[24];
            std::strftime(when, sizeof(when), "%H:%M", &local);
            ++count;
            page += "<div class=\"card\"><b>" + std::string(when) +
                    "</b> &mdash; " + HtmlEscape(line.substr(bar + 1)) +
                    "</div>";
        }
        if (count == 0)
            page += "<div class=\"card muted\">Nothing coming up.</div>";
    }

    page += "<h2>Today's handover</h2>";
    {
        std::vector<std::string> lines = FileLines(HandoverPath());
        if (lines.empty())
            page += "<div class=\"card muted\">Empty.</div>";
        for (const std::string& line : lines)
            page += "<div class=\"card\">" + HtmlEscape(line) + "</div>";
    }

    page += "<h2>Last notes</h2>";
    {
        std::vector<std::string> lines = FileLines(NotesPath());
        if (lines.empty()) page += "<div class=\"card muted\">None.</div>";
        std::size_t start = lines.size() > 15 ? lines.size() - 15 : 0;
        for (std::size_t i = start; i < lines.size(); ++i)
            page += "<div class=\"card\">" + HtmlEscape(lines[i]) + "</div>";
    }

    page += "<h2>Running low</h2>";
    {
        std::vector<StockItem> items = ReadStock();
        if (items.empty())
            page += "<div class=\"card muted\">No stock list on this machine.</div>";
        int count = 0;
        for (const StockItem& item : items) {
            if (item.qty > item.min_qty) continue;
            ++count;
            page += "<div class=\"card\">" + HtmlEscape(item.name) +
                    " &mdash; <b>" + std::to_string(item.qty) +
                    "</b> left (min " + std::to_string(item.min_qty) +
                    ")</div>";
        }
        if (count == 0 && !items.empty())
            page += "<div class=\"card muted\">Shelves are healthy.</div>";
    }

    page += "<h2>Waste</h2>";
    {
        std::vector<WasteEntry> entries = ReadWaste();
        if (entries.empty()) {
            page += "<div class=\"card muted\">No waste recorded.</div>";
        } else {
            std::vector<std::string> periods = {"today", "week"};
            for (const std::string& p : periods) {
                std::vector<WasteEntry> in = WasteInPeriod(entries, p);
                std::vector<std::string> units;
                std::vector<double> sums;
                for (const WasteEntry& e : in) {
                    bool found = false;
                    for (std::size_t i = 0; i < units.size(); ++i) {
                        if (units[i] == e.unit) {
                            sums[i] += e.qty;
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        units.push_back(e.unit);
                        sums.push_back(e.qty);
                    }
                }
                std::string spoken;
                for (std::size_t i = 0; i < units.size() && i < 3; ++i) {
                    spoken += NumText(sums[i]) + " " + units[i];
                    if (i + 1 < units.size() && i < 2) spoken += " + ";
                }
                page += "<div class=\"card\"><b>" + HtmlEscape(p) +
                        ":</b> " + (spoken.empty() ? "0" : spoken) + "</div>";
            }
            page += "<div class=\"muted\" style=\"margin:4px 0\">Recent records</div>";
            std::size_t start =
                entries.size() > 5 ? entries.size() - 5 : 0;
            for (std::size_t i = entries.size(); i > start; --i) {
                const WasteEntry& e = entries[i - 1];
                page += "<div class=\"card\">" + HtmlEscape(e.item) +
                        " &mdash; <b>" + NumText(e.qty) + " " +
                        HtmlEscape(e.unit) + "</b> &middot; " +
                        HtmlEscape(e.reason) + " &middot; " +
                        HtmlEscape(e.shift) + "</div>";
            }
        }
    }

    page += "<h2>Production</h2>";
    {
        std::vector<ProductionEntry> entries = ReadProduction();
        if (entries.empty()) {
            page += "<div class=\"card muted\">No production recorded.</div>";
        } else {
            std::vector<ProductionEntry> today;
            for (const ProductionEntry& e : entries) {
                if (e.ts.rfind(TodayStamp(), 0) == 0) today.push_back(e);
            }
            double good = 0;
            double rejected = 0;
            for (const ProductionEntry& e : today) {
                if (e.quality == "good") good += e.qty;
                else rejected += e.qty;
            }
            page += "<div class=\"card\"><b>Today:</b> " + NumText(good) +
                    " good &middot; " + NumText(rejected) + " rejected</div>";
            page += "<div class=\"muted\" style=\"margin:4px 0\">Recent</div>";
            std::size_t start =
                entries.size() > 3 ? entries.size() - 3 : 0;
            for (std::size_t i = entries.size(); i > start; --i) {
                const ProductionEntry& e = entries[i - 1];
                page += "<div class=\"card\">" + HtmlEscape(e.product) +
                        " &mdash; <b>" + NumText(e.qty) + " " +
                        HtmlEscape(e.unit) + "</b> " + e.quality + " &middot; " +
                        e.shift + " shift</div>";
            }
        }
    }

    page += "<h2>Suppliers</h2>";
    {
        std::vector<SupplierState> states = ResolveSuppliers();
        int active = 0;
        for (const SupplierState& s : states) {
            if (s.status != "active") continue;
            ++active;
            page += "<div class=\"card\">" + HtmlEscape(s.name) +
                    " &middot; " + HtmlEscape(s.id) +
                    (s.note.empty()
                         ? ""
                         : " &middot; <span class=\"muted\">" +
                               HtmlEscape(s.note) + "</span>") +
                    "</div>";
        }
        if (active == 0)
            page += "<div class=\"card muted\">No active suppliers.</div>";
    }

    page += "<h2>Appointments</h2>";
    {
        std::vector<AppointmentState> states = ResolveAppointments();
        std::vector<AppointmentState> today;
        std::vector<AppointmentState> coming;
        std::time_t now = std::time(nullptr);
        for (const AppointmentState& a : states) {
            if (a.status != "ACTIVE") continue;
            if (a.date == TodayStamp()) today.push_back(a);
            else if (AppointmentWhen(a) >= now) coming.push_back(a);
        }
        for (std::size_t i = 0; i + 1 < today.size(); ++i) {
            for (std::size_t j = i + 1; j < today.size(); ++j) {
                if (today[j].time < today[i].time) std::swap(today[i], today[j]);
            }
        }
        for (std::size_t i = 0; i + 1 < coming.size(); ++i) {
            for (std::size_t j = i + 1; j < coming.size(); ++j) {
                if (AppointmentWhen(coming[j]) < AppointmentWhen(coming[i]))
                    std::swap(coming[i], coming[j]);
            }
        }
        if (today.empty() && coming.empty())
            page += "<div class=\"card muted\">No appointments.</div>";
        for (const AppointmentState& a : today)
            page += "<div class=\"card\"><b>Today " + a.time + "</b> &mdash; " +
                    HtmlEscape(a.event) + "</div>";
        for (std::size_t i = 0; i < coming.size() && i < 4; ++i)
            page += "<div class=\"card\"><b>" + coming[i].date + " " +
                    coming[i].time + "</b> &mdash; " +
                    HtmlEscape(coming[i].event) + "</div>";
    }

    page += "<h2>Customers</h2>";
    {
        int active = 0;
        for (const PartyState& s : ResolveCustomers()) {
            if (s.status != "active") continue;
            ++active;
            page += "<div class=\"card\">" + HtmlEscape(s.name) +
                    " &middot; " + HtmlEscape(s.id) +
                    (s.note.empty()
                         ? ""
                         : " &middot; <span class=\"muted\">" +
                               HtmlEscape(s.note) + "</span>") +
                    "</div>";
        }
        if (active == 0)
            page += "<div class=\"card muted\">No active customers.</div>";
    }

    page += "<h2>Weekly report</h2>";
    {
        std::time_t start = MondayOfWeek();
        std::time_t end = std::time(nullptr);
        double cash_in = 0;
        double cash_out = 0;
        int money_entries = 0;
        MoneyInRange(start, end, &cash_in, &cash_out, &money_entries);
        int done = 0;
        int open = 0;
        for (const std::string& line : FileLines(TasksPath())) {
            if (line.rfind("0|", 0) == 0) ++open;
            else if (line.rfind("1|", 0) == 0) ++done;
        }
        std::vector<WasteEntry> waste_all = ReadWaste();
        int waste_count = 0;
        for (const WasteEntry& e : waste_all) {
            if (InRange(e.ts, start, end)) ++waste_count;
        }
        double good = 0;
        double rejected = 0;
        for (const ProductionEntry& e : ReadProduction()) {
            if (InRange(e.ts, start, end)) {
                if (e.quality == "good") good += e.qty;
                else rejected += e.qty;
            }
        }
        page += "<div class=\"card muted\">Week so far</div>";
        page += "<div class=\"card\">Tasks: <b>" + std::to_string(done) +
                "</b> done, " + std::to_string(open) + " open</div>";
        page += "<div class=\"card\">Money: <b>" + NumText(cash_in) +
                "</b> in, " + NumText(cash_out) + " out, net " +
                NumText(cash_in - cash_out) + "</div>";
        page += "<div class=\"card\">Waste: " +
                std::to_string(waste_count) + " records</div>";
        page += "<div class=\"card\">Production: " + NumText(good) +
                " good, " + NumText(rejected) + " rejected</div>";
    }

    page += "<div class=\"muted\" style=\"margin-top:24px\">Heka runs on this machine only. "
            "This page answers on the local network and nothing leaves the building.</div>";
    page += "</body></html>";
    return page;
}

void ServeBoard() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return;
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) return;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8318);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) !=
            0 ||
        listen(listener, 4) != 0) {
        closesocket(listener);
        return;
    }
    for (;;) {
        SOCKET client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            Sleep(500);
            continue;
        }
        char req[2048] = {0};
        recv(client, req, sizeof(req) - 1, 0);
        std::string request(req);
        std::string response;
        std::size_t sp1 = request.find(' ');
        std::size_t sp2 =
            sp1 == std::string::npos ? std::string::npos
                                     : request.find(' ', sp1 + 1);
        std::string path =
            (sp1 == std::string::npos || sp2 == std::string::npos)
                ? "/"
                : request.substr(sp1 + 1, sp2 - sp1 - 1);
        std::string route = path;
        std::string query;
        std::size_t qm = path.find('?');
        if (qm != std::string::npos) {
            route = path.substr(0, qm);
            query = path.substr(qm + 1);
        }
        std::string who = SanitizeLine(QueryParam(query, "who"));
        if (who.size() > 32) who = who.substr(0, 32);
        if (route == "/done") {
            std::string nv = QueryParam(query, "n");
            if (nv.empty()) nv = query;
            int target = 0;
            try {
                target = std::stoi(Trimmed(nv));
            } catch (...) {
                target = 0;
            }
            MarkTaskDone(target, who);
            std::string back = "/";
            if (!who.empty()) {
                back += "?who=";
                for (char c : who)
                    back += (c == ' ') ? "%20" : std::string(1, c);
            }
            response = "HTTP/1.0 303 See Other\r\nLocation: " + back +
                       "\r\nConnection: close\r\n\r\n";
        } else if (route == "/") {
            response = "HTTP/1.0 200 OK\r\nContent-Type: text/html; "
                       "charset=utf-8\r\nConnection: close\r\n\r\n" +
                       BoardPage(who);
        } else if (route == "/logo") {
            Brand brand = LoadBrand();
            std::string bytes = ReadFileText(ConfigDir() + brand.logo);
            if (bytes.empty()) {
                response = "HTTP/1.0 404 Not Found\r\nContent-Type: "
                           "text/plain\r\nConnection: close\r\n\r\nno logo";
            } else {
                std::string type = "image/png";
                if (brand.logo.size() > 4) {
                    std::string ext = Lower(brand.logo.substr(
                        brand.logo.size() - 4));
                    if (ext == ".jpg" || ext == "jpeg") type = "image/jpeg";
                    else if (ext == ".gif") type = "image/gif";
                    else if (ext == ".svg") type = "image/svg+xml";
                    else if (ext == ".ico") type = "image/x-icon";
                    else if (ext == ".webp") type = "image/webp";
                }
                response = "HTTP/1.0 200 OK\r\nContent-Type: " + type +
                           "\r\nContent-Length: " +
                           std::to_string(bytes.size()) +
                           "\r\nConnection: close\r\n\r\n" + bytes;
            }
        } else {
            response = "HTTP/1.0 404 Not Found\r\nContent-Type: "
                       "text/plain\r\nConnection: close\r\n\r\nnot found";
        }
        send(client, response.data(), static_cast<int>(response.size()), 0);
        closesocket(client);
    }
}

DWORD WINAPI BoardThread(LPVOID) {
    ServeBoard();
    return 0;
}

// ---------------- spoken intents (performed, then confirmed by voice) ------

void ApplyAutostart() {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER,
                      "Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
        return;
    }
    if (g_autostart_wanted == "yes") {
        char path[MAX_PATH];
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        std::string cmd = std::string("\"") + path + "\"";
        RegSetValueExA(key, "Heka", 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(cmd.c_str()),
                       static_cast<DWORD>(cmd.size() + 1));
    } else {
        RegDeleteValueA(key, "Heka");
    }
    RegCloseKey(key);
}

std::string SpeakableBrainReport() {
    std::string model = g_model;
    std::size_t slash = model.find_last_of("\\/");
    if (slash != std::string::npos) model = model.substr(slash + 1);
    std::string clean;
    for (char c : model) {
        if (c == '-' || c == '.') clean += ' ';
        else clean += c;
    }
    return "I run on " + clean + ", thinking " + std::to_string(g_context) +
           " tokens deep. " + g_dna_note + ".";
}

// returns true if the app should hide (stop listening)
bool ExecuteIntent(const std::string& tag_inner) {
    std::size_t colon = tag_inner.find(':');
    std::string verb = (colon == std::string::npos)
                           ? Trimmed(tag_inner)
                           : Trimmed(tag_inner.substr(0, colon));
    std::string value = (colon == std::string::npos)
                            ? ""
                            : Trimmed(tag_inner.substr(colon + 1));
    std::string lv = Lower(value);

    if (verb == "rename") {
        if (value.empty() || value.size() > 32) {
            Speak("That name did not survive the journey. Try again, please.");
            return false;
        }
        g_name = value;
        std::string gender = GenderFromName(value);
        g_main_voice = (gender == "neutral") ? "" : PickRandomVoice(gender);
        SaveConfig();
        g_history.clear();
        g_history.push_back({"system", BuildSystemPrompt()});
        Speak("So I am " + g_name + ". Every trace of the old name is gone.");
        return false;
    }
    if (verb == "persona") {
        if (lv == "butler" || lv == "friend" || lv == "quiet") {
            g_persona = lv;
            SaveConfig();
            g_history.clear();
            g_history.push_back({"system", BuildSystemPrompt()});
            if (g_persona == "butler") Speak("As you wish, sir. Butler mode.");
            else if (g_persona == "friend") Speak("Done. We are just two friends talking now.");
            else Speak("Understood. Fewer words from now on.");
        } else {
            Speak("Say butler, friend, or quiet.");
        }
        return false;
    }
    if (verb == "register") {
        if (lv == "formal" || lv == "strict" || lv == "official") {
            g_register = "formal";
        } else if (lv == "normal" || lv == "casual" || lv == "relaxed") {
            g_register = "normal";
        } else {
            Speak("Say: talk formal, or talk normal.");
            return false;
        }
        SaveConfig();
        g_history.clear();
        g_history.push_back({"system", BuildSystemPrompt()});
        Speak(g_register == "formal"
                  ? "Formal register on. I will speak properly, in every language."
                  : "Back to normal. Easy talk, the way friends do.");
        return false;
    }
    if (verb == "autostart") {
        g_autostart_wanted = (lv == "on" || lv == "yes") ? "yes" : "no";
        SaveConfig();
        ApplyAutostart();
        Speak(g_autostart_wanted == "yes"
                  ? "I will wake up with this machine from now on."
                  : "I will wait for you to summon me instead.");
        return false;
    }
    if (verb == "scan") {
        Dna d = ScanDna();
        Speak("This body: " + DnaText(d) + ". " + SpeakableBrainReport());
        return false;
    }
    if (verb == "brain") {
        Speak(SpeakableBrainReport());
        return false;
    }
    if (verb == "note") {
        if (lv == "read" || lv == "list") {
            std::vector<std::string> lines = FileLines(NotesPath());
            if (lines.empty()) {
                Speak("I have nothing written down yet.");
                return false;
            }
            std::string spoken;
            std::size_t start = lines.size() > 3 ? lines.size() - 3 : 0;
            for (std::size_t i = start; i < lines.size(); ++i) {
                spoken += lines[i] + ". ";
            }
            Speak("Last notes: " + spoken);
            return false;
        }
        std::string text = SanitizeLine(value);
        if (text.empty()) {
            Speak("What should I write down?");
            return false;
        }
        AppendLine(NotesPath(), ClockStamp() + " - " + text);
        Speak("Noted.");
        return false;
    }
    if (verb == "task") {
        std::size_t sub = value.find(':');
        std::string op = (sub == std::string::npos)
                             ? lv
                             : Lower(value.substr(0, sub));
        std::string rest = (sub == std::string::npos)
                               ? ""
                               : value.substr(sub + 1);
        if (op == "list") {
            std::vector<std::string> open;
            for (const std::string& line : FileLines(TasksPath())) {
                if (line.rfind("0|", 0) == 0) open.push_back(line.substr(2));
            }
            if (open.empty()) {
                Speak("The list is clear. Nothing open.");
                return false;
            }
            std::string spoken;
            for (std::size_t i = 0; i < open.size() && i < 5; ++i) {
                spoken += std::to_string(i + 1) + ": " + open[i] + ". ";
            }
            Speak("You have " + std::to_string(open.size()) + " open. " +
                  spoken);
            return false;
        }
        if (op == "done") {
            int target = 0;
            try {
                target = std::stoi(Trimmed(rest));
            } catch (...) {
                target = 0;
            }
            if (!MarkTaskDone(target)) {
                Speak(target < 1
                          ? "Which number on the list is done?"
                          : "There is no task number " +
                                std::to_string(target) +
                                " on the open list.");
                return false;
            }
            Speak("Done. One less thing.");
            return false;
        }
        std::string text = SanitizeLine(rest.empty() ? value : rest);
        if (text.empty()) {
            Speak("What task should I add?");
            return false;
        }
        AppendLine(TasksPath(), "0|" + text);
        Speak("On the list: " + text);
        return false;
    }
    if (verb == "remind") {
        std::size_t sub = value.find(':');
        if (sub == std::string::npos) {
            Speak("Remind you when, and of what?");
            return false;
        }
        int minutes = 0;
        try {
            minutes = std::stoi(Trimmed(value.substr(0, sub)));
        } catch (...) {
            minutes = 0;
        }
        std::string text = SanitizeLine(value.substr(sub + 1));
        if (minutes < 1 || minutes > 60 * 24 * 7 || text.empty()) {
            Speak("Give me a number of minutes and what to remind you of.");
            return false;
        }
        long long due = static_cast<long long>(std::time(nullptr)) +
                        static_cast<long long>(minutes) * 60;
        AppendLine(RemindersPath(), std::to_string(due) + "|" + text);
        Speak("I will remind you in " + std::to_string(minutes) +
              " minutes" + std::string(minutes == 1 ? "" : "s") + ": " + text);
        return false;
    }
    if (verb == "handover") {
        if (lv == "read" || lv == "list") {
            std::vector<std::string> lines = FileLines(HandoverPath());
            if (lines.empty()) {
                Speak("The handover for today is empty.");
                return false;
            }
            std::string spoken;
            for (std::size_t i = 0; i < lines.size() && i < 5; ++i) {
                spoken += lines[i] + ". ";
            }
            Speak("Today's handover, " +
                  std::to_string(lines.size()) + " notes. " + spoken);
            return false;
        }
        std::string text = SanitizeLine(value);
        if (text.empty()) {
            Speak("What should go in the handover?");
            return false;
        }
        AppendLine(HandoverPath(), ClockStamp() + " - " + text);
        Speak("In the handover.");
        return false;
    }
    if (verb == "stock") {
        std::vector<StockItem> items = ReadStock();
        if (items.empty()) {
            Speak("There is no stock list on this machine. Put a stock.csv "
                  "next to me and I will keep the shelves.");
            return false;
        }
        if (lv == "low" || lv == "order") {
            std::string spoken;
            std::string order;
            int count = 0;
            for (const StockItem& item : items) {
                if (item.qty > item.min_qty) continue;
                ++count;
                spoken += item.name + ", " + std::to_string(item.qty) +
                          " left. ";
                order += item.name + "," + std::to_string(item.min_qty) + "\n";
            }
            if (count == 0) {
                Speak("Nothing is running low. The shelves are healthy.");
                return false;
            }
            if (lv == "order") {
                std::string path =
                    ConfigDir() + "order_" + TodayStamp() + ".txt";
                WriteFileText(path, order);
                Speak("Order list ready, " + std::to_string(count) +
                      " items. I will not send anything - a human approves "
                      "and sends it. " + spoken);
                return false;
            }
            Speak("Running low: " + spoken);
            return false;
        }
        std::string q = Lower(SanitizeLine(value));
        if (q.empty()) {
            Speak("Which item should I check?");
            return false;
        }
        for (const StockItem& item : items) {
            std::string name = Lower(item.name);
            if (name.find(q) == std::string::npos &&
                q.find(name) == std::string::npos) {
                continue;
            }
            if (item.qty > 0) {
                Speak(item.name + ": " + std::to_string(item.qty) +
                      " in stock.");
            } else {
                Speak(item.name + " is finished. Nothing on the shelf.");
            }
            return false;
        }
        Speak("I do not have " + SanitizeLine(value) + " in the stock list.");
        return false;
    }
    if (verb == "sold" || verb == "spent") {
        std::size_t sub = value.find(':');
        if (sub == std::string::npos) {
            Speak(verb == "sold" ? "Sold for how much?"
                                 : "Spent how much?");
            return false;
        }
        int amount = 0;
        try {
            amount = std::stoi(Trimmed(value.substr(0, sub)));
        } catch (...) {
            amount = 0;
        }
        std::string what = SanitizeLine(value.substr(sub + 1));
        if (amount < 1 || amount > 100000000 || what.empty()) {
            Speak("Give me the number and what it was for.");
            return false;
        }
        int verdict = ConfirmByVoice(
            "Record " + std::to_string(amount) +
            (verb == "sold" ? " in for " : " out for ") + what + "?");
        if (verdict == 0) {
            Speak("Not recorded.");
            return false;
        }
        if (verdict == -1) {
            Speak("I did not hear a clear yes, so nothing was recorded. "
                  "Say it again please.");
            return false;
        }
        AppendLine(MoneyPath(), ClockStamp() + "," +
                                    (verb == "sold" ? "in," : "out,") +
                                    std::to_string(amount) + "," + what);
        Speak("Recorded. " + std::to_string(amount) +
              (verb == "sold" ? " in." : " out."));
        return false;
    }
    if (verb == "money") {
        int cash_in = 0;
        int cash_out = 0;
        int entries = 0;
        TodayMoney(&cash_in, &cash_out, &entries);
        if (entries == 0) {
            Speak("No money recorded today yet. Say sold or spent and the "
                  "amount, and I will keep the count.");
            return false;
        }
        Speak("Today: " + std::to_string(cash_in) + " in, " +
              std::to_string(cash_out) + " out, " +
              std::to_string(cash_in - cash_out) + " net, from " +
              std::to_string(entries) + " entries.");
        return false;
    }
    if (verb == "briefing" || verb == "day") {
        Speak(DayBriefing());
        return false;
    }
    if (verb == "waste_record") {
        std::string parts[6];
        int count = 0;
        std::size_t start = 0;
        for (;;) {
            std::size_t bar = value.find('|', start);
            parts[count++] = (bar == std::string::npos)
                                 ? value.substr(start)
                                 : value.substr(start, bar - start);
            if (bar == std::string::npos || count >= 6) break;
            start = bar + 1;
        }
        if (count < 4) {
            Speak("Say waste, the item, how much, and why.");
            return false;
        }
        std::string item = SanitizeLine(parts[0]);
        std::string unit = Lower(SanitizeLine(parts[2]));
        std::string reason = SanitizeLine(parts[3]);
        double qty = 0;
        try {
            qty = std::stod(parts[1]);
        } catch (...) {
            qty = 0;
        }
        if (item.empty() || qty <= 0 || reason.empty()) {
            Speak("Say waste, the item, how much, and why.");
            return false;
        }
        if (unit != "kg" && unit != "g" && unit != "liter" &&
            unit != "ml" && unit != "piece") {
            Speak("In what unit? Say kilos, grams, liters, milliliters, or "
                  "pieces.");
            return false;
        }
        std::string shift = (count >= 5 && !parts[4].empty())
                                ? SanitizeLine(parts[4])
                                : ShiftFromClock();
        int verdict = ConfirmByVoice(NumText(qty) + " " + unit + " of " +
                                     item + " wasted because of " + reason);
        if (verdict == 0) {
            Speak("Nothing recorded.");
            return false;
        }
        if (verdict == -1) {
            Speak("I did not hear a clear yes, so nothing was recorded. "
                  "Say it again please.");
            return false;
        }
        bool saved = AppendVerified(
            WastePath(), WasteStamp() + "," + item + "," + NumText(qty) +
                             "," + unit + "," + reason + "," + shift);
        Speak(saved ? "Waste recorded."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "waste_today") {
        std::vector<WasteEntry> today =
            WasteInPeriod(ReadWaste(), "today");
        if (today.empty()) {
            Speak("Nothing recorded as wasted today.");
            return false;
        }
        std::string spoken;
        for (std::size_t i = 0; i < today.size() && i < 5; ++i) {
            spoken += NumText(today[i].qty) + " " + today[i].unit + " of " +
                      today[i].item + ". ";
        }
        Speak("Today's waste: " + spoken);
        return false;
    }
    if (verb == "waste_item_period") {
        std::size_t bar = value.find('|');
        std::string item = Lower(SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar)));
        std::string period =
            bar == std::string::npos ? "week" : Lower(value.substr(bar + 1));
        if (period != "today" && period != "week" && period != "month" &&
            period != "all") {
            period = "week";
        }
        std::vector<WasteEntry> in = WasteInPeriod(ReadWaste(), period);
        std::vector<std::string> units;
        std::vector<double> sums;
        for (const WasteEntry& e : in) {
            if (Lower(e.item).find(item) == std::string::npos &&
                item.find(Lower(e.item)) == std::string::npos) {
                continue;
            }
            bool found = false;
            for (std::size_t i = 0; i < units.size(); ++i) {
                if (units[i] == e.unit) {
                    sums[i] += e.qty;
                    found = true;
                    break;
                }
            }
            if (!found) {
                units.push_back(e.unit);
                sums.push_back(e.qty);
            }
        }
        if (units.empty()) {
            Speak("No recorded waste of " + SanitizeLine(
                bar == std::string::npos ? value : value.substr(0, bar)) +
                  " in that period.");
            return false;
        }
        std::string spoken;
        for (std::size_t i = 0; i < units.size() && i < 3; ++i) {
            spoken += NumText(sums[i]) + " " + units[i];
            if (i + 2 < units.size()) spoken += ", ";
            else if (i + 2 == units.size()) spoken += " and ";
        }
        Speak("Recorded waste of " + SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar)) +
              ": " + spoken + ".");
        return false;
    }
    if (verb == "waste_top_reason") {
        std::vector<WasteEntry> in = WasteInPeriod(ReadWaste(), "all");
        if (in.empty()) {
            Speak("No waste recorded yet.");
            return false;
        }
        std::vector<std::string> reasons;
        std::vector<int> counts;
        for (const WasteEntry& e : in) {
            bool found = false;
            for (std::size_t i = 0; i < reasons.size(); ++i) {
                if (Lower(reasons[i]) == Lower(e.reason)) {
                    ++counts[i];
                    found = true;
                    break;
                }
            }
            if (!found) {
                reasons.push_back(e.reason);
                counts.push_back(1);
            }
        }
        std::size_t best = 0;
        for (std::size_t i = 1; i < reasons.size(); ++i) {
            if (counts[i] > counts[best]) best = i;
        }
        Speak("The most common recorded reason for waste is " +
              reasons[best] + ", with " + std::to_string(counts[best]) +
              " records.");
        return false;
    }
    if (verb == "waste_report") {
        std::string period = Lower(SanitizeLine(value));
        if (period != "today" && period != "week" && period != "month" &&
            period != "all") {
            period = "week";
        }
        std::vector<WasteEntry> in = WasteInPeriod(ReadWaste(), period);
        if (in.empty()) {
            Speak("No waste recorded in that period.");
            return false;
        }
        std::vector<std::string> labels;
        std::vector<double> sums;
        for (const WasteEntry& e : in) {
            std::string label = Lower(e.item) + " " + e.unit;
            bool found = false;
            for (std::size_t i = 0; i < labels.size(); ++i) {
                if (labels[i] == label) {
                    sums[i] += e.qty;
                    found = true;
                    break;
                }
            }
            if (!found) {
                labels.push_back(label);
                sums.push_back(e.qty);
            }
        }
        std::string spoken;
        for (std::size_t i = 0; i < labels.size() && i < 5; ++i) {
            spoken += NumText(sums[i]) + " of " + labels[i];
            spoken += (i + 1 < labels.size() && i < 4) ? ", " : ". ";
        }
        Speak("Waste report for this " + period + ": " +
              std::to_string(in.size()) + " records. " + spoken);
        return false;
    }
    if (verb == "branch_setup") {
        std::string name = SanitizeLine(value);
        if (name.empty()) {
            Speak("What is this place's branch name?");
            return false;
        }
        std::string id;
        std::string old_name;
        std::string created;
        if (ReadBranch(&id, &old_name, &created)) {
            Speak("This place already has a branch identity: " + old_name +
                  ". Say rename the branch to change it.");
            return false;
        }
        int verdict = ConfirmByVoice("Should this place be recorded as " +
                                     name + "?");
        if (verdict != 1) {
            Speak(verdict == 0 ? "Not set up."
                               : "I did not hear a clear yes. Say set up "
                                 "the branch again.");
            return false;
        }
        std::string new_id = NewId("BR");
        WriteFileText(BranchPath(), new_id + "," + CsvSafe(name) + "," +
                                        WasteStamp());
        Speak("Recorded. This is branch " + name + ", identity " + new_id +
              ". Remember it.");
        return false;
    }
    if (verb == "branch") {
        std::string id;
        std::string name;
        std::string created;
        if (ReadBranch(&id, &name, &created)) {
            Speak("This is branch " + name + ", identity " + id + ".");
        } else {
            Speak("No branch identity yet. Say set up the branch to fix "
                  "that.");
        }
        return false;
    }
    if (verb == "branch_rename") {
        std::string name = SanitizeLine(value);
        std::string id;
        std::string old_name;
        std::string created;
        if (!ReadBranch(&id, &old_name, &created)) {
            Speak("There is no branch identity to rename yet.");
            return false;
        }
        if (name.empty()) {
            Speak("Rename the branch to what?");
            return false;
        }
        int verdict =
            ConfirmByVoice("Rename this branch from " + old_name + " to " +
                           name + "?");
        if (verdict != 1) {
            Speak(verdict == 0 ? "The old name stays."
                               : "I did not hear a clear yes, so the name "
                                 "stays.");
            return false;
        }
        WriteFileText(BranchPath(), id + "," + CsvSafe(name) + "," + created);
        Speak("Done. This is branch " + name + " now. Identity unchanged.");
        return false;
    }
    if (verb == "branch_details") {
        std::string id;
        std::string name;
        std::string created;
        if (!ReadBranch(&id, &name, &created)) {
            Speak("No branch identity yet. Say set up the branch.");
            return false;
        }
        Speak("Branch " + name + ", identity " + id + ", recorded since " +
              (created.empty() ? "an unknown date" : created.substr(0, 10)) +
              ". All its records stay on this machine.");
        return false;
    }
    if (verb == "branch_status") {
        std::string id;
        std::string name;
        std::string created;
        bool has = ReadBranch(&id, &name, &created);
        int production_count =
            static_cast<int>(ReadProduction().size());
        int active = 0;
        for (const SupplierState& s : ResolveSuppliers()) {
            if (s.status == "active") ++active;
        }
        Speak(has ? "Branch " + name + " is healthy. " +
                         std::to_string(production_count) +
                         " production records and " + std::to_string(active) +
                         " active suppliers on this machine. Nothing is "
                         "synced anywhere."
                  : "No branch identity yet, but " +
                         std::to_string(production_count) +
                         " production records live here. Say set up the "
                         "branch.");
        return false;
    }
    if (verb == "production_record") {
        std::string parts[5];
        int count = 0;
        std::size_t start = 0;
        for (;;) {
            std::size_t bar = value.find('|', start);
            parts[count++] = (bar == std::string::npos)
                                 ? value.substr(start)
                                 : value.substr(start, bar - start);
            if (bar == std::string::npos || count >= 5) break;
            start = bar + 1;
        }
        if (count < 4) {
            Speak("Say production, the product, how many, the unit, and "
                  "whether it is good or rejected.");
            return false;
        }
        std::string product = SanitizeLine(parts[0]);
        double qty = 0;
        try {
            qty = std::stod(parts[1]);
        } catch (...) {
            qty = 0;
        }
        std::string unit = Lower(SanitizeLine(parts[2]));
        std::string quality = Lower(SanitizeLine(parts[3]));
        if (quality == "defective" || quality == "bad" ||
            quality == "rejected") {
            quality = "rejected";
        } else if (quality == "good" || quality == "ok") {
            quality = "good";
        } else {
            Speak("Was it good output or rejected output?");
            return false;
        }
        if (product.empty() || qty <= 0) {
            Speak("Say production, the product, how many, the unit, and "
                  "whether it is good or rejected.");
            return false;
        }
        int verdict = ConfirmByVoice("Record " + NumText(qty) + " " + unit +
                                     " of " + product + " as " + quality +
                                     " production?");
        if (verdict == 0) {
            Speak("Nothing recorded.");
            return false;
        }
        if (verdict == -1) {
            Speak("I did not hear a clear yes, so nothing was recorded. "
                  "Say it again please.");
            return false;
        }
        bool saved = AppendVerified(
            ProductionPath(),
            WasteStamp() + "," + BranchColumn() + "," + CsvSafe(product) +
                "," + NumText(qty) + "," + unit + "," + quality + "," +
                ShiftFromClock());
        Speak(saved ? "Production recorded."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "production_today") {
        std::vector<ProductionEntry> entries = ReadProduction();
        double good = 0;
        double rejected = 0;
        int count = 0;
        std::vector<std::string> labels;
        std::vector<double> sums;
        std::vector<std::string> kinds;
        for (const ProductionEntry& e : entries) {
            if (e.ts.rfind(TodayStamp(), 0) != 0) continue;
            ++count;
            if (e.quality == "good") good += e.qty;
            else rejected += e.qty;
            std::string label = e.product + " " + e.unit;
            bool found = false;
            for (std::size_t i = 0; i < labels.size(); ++i) {
                if (labels[i] == label) {
                    sums[i] += e.qty;
                    found = true;
                    break;
                }
            }
            if (!found) {
                labels.push_back(label);
                sums.push_back(e.qty);
            }
        }
        if (count == 0) {
            Speak("No production recorded today yet.");
            return false;
        }
        std::string spoken;
        for (std::size_t i = 0; i < labels.size() && i < 3; ++i) {
            spoken += NumText(sums[i]) + " of " + labels[i] + ". ";
        }
        Speak("Today: " + spoken + std::to_string(count) +
              " records, " + NumText(good) + " good, " + NumText(rejected) +
              " rejected.");
        return false;
    }
    if (verb == "production_item_period") {
        std::size_t bar = value.find('|');
        std::string product = Lower(SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar)));
        std::string period =
            bar == std::string::npos ? "week" : Lower(value.substr(bar + 1));
        if (period != "today" && period != "week" && period != "month" &&
            period != "all") {
            period = "week";
        }
        std::vector<ProductionEntry> all = ReadProduction();
        std::time_t now = std::time(nullptr);
        double good = 0;
        double rejected = 0;
        int count = 0;
        for (const ProductionEntry& e : all) {
            if (Lower(e.product).find(product) == std::string::npos &&
                product.find(Lower(e.product)) == std::string::npos) {
                continue;
            }
            if (period == "today" && e.ts.rfind(TodayStamp(), 0) != 0) {
                continue;
            }
            if (period == "week" && WasteDate(e.ts) < now - 6 * 86400) {
                continue;
            }
            if (period == "month" && WasteDate(e.ts) < now - 29 * 86400) {
                continue;
            }
            ++count;
            if (e.quality == "good") good += e.qty;
            else rejected += e.qty;
        }
        if (count == 0) {
            Speak("No production of " + SanitizeLine(
                bar == std::string::npos ? value : value.substr(0, bar)) +
                  " recorded in that period.");
            return false;
        }
        Speak("Production of " + SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar)) +
              ": " + NumText(good) + " good, " + NumText(rejected) +
              " rejected, across " + std::to_string(count) + " records.");
        return false;
    }
    if (verb == "production_report") {
        std::string period = Lower(SanitizeLine(value));
        if (period != "today" && period != "week" && period != "month" &&
            period != "all") {
            period = "week";
        }
        std::vector<ProductionEntry> all = ReadProduction();
        std::time_t now = std::time(nullptr);
        std::vector<std::string> labels;
        std::vector<double> good;
        std::vector<double> rejected;
        int count = 0;
        for (const ProductionEntry& e : all) {
            if (period == "today" && e.ts.rfind(TodayStamp(), 0) != 0) {
                continue;
            }
            if (period == "week" && WasteDate(e.ts) < now - 6 * 86400) {
                continue;
            }
            if (period == "month" && WasteDate(e.ts) < now - 29 * 86400) {
                continue;
            }
            ++count;
            std::string label = e.product + " " + e.unit;
            std::size_t i = 0;
            for (; i < labels.size(); ++i) {
                if (labels[i] == label) break;
            }
            if (i == labels.size()) {
                labels.push_back(label);
                good.push_back(0);
                rejected.push_back(0);
            }
            if (e.quality == "good") good[i] += e.qty;
            else rejected[i] += e.qty;
        }
        if (count == 0) {
            Speak("No production recorded in that period.");
            return false;
        }
        std::string spoken;
        for (std::size_t i = 0; i < labels.size() && i < 4; ++i) {
            spoken += labels[i] + ": " + NumText(good[i]) + " good, " +
                      NumText(rejected[i]) + " rejected. ";
        }
        Speak("Production report for this " + period + ": " + spoken);
        return false;
    }
    if (verb == "production_shift_report") {
        std::string period = Lower(SanitizeLine(value));
        if (period != "today" && period != "week" && period != "month" &&
            period != "all") {
            period = "week";
        }
        std::vector<ProductionEntry> all = ReadProduction();
        std::time_t now = std::time(nullptr);
        std::vector<std::string> shifts;
        std::vector<double> sums;
        for (const ProductionEntry& e : all) {
            if (e.quality != "good") continue;
            if (period == "today" && e.ts.rfind(TodayStamp(), 0) != 0) {
                continue;
            }
            if (period == "week" && WasteDate(e.ts) < now - 6 * 86400) {
                continue;
            }
            if (period == "month" && WasteDate(e.ts) < now - 29 * 86400) {
                continue;
            }
            bool found = false;
            for (std::size_t i = 0; i < shifts.size(); ++i) {
                if (shifts[i] == e.shift) {
                    sums[i] += e.qty;
                    found = true;
                    break;
                }
            }
            if (!found) {
                shifts.push_back(e.shift);
                sums.push_back(e.qty);
            }
        }
        if (shifts.empty()) {
            Speak("No good production recorded in that period.");
            return false;
        }
        std::string spoken;
        for (std::size_t i = 0; i < shifts.size(); ++i) {
            spoken += shifts[i] + " shift " + NumText(sums[i]);
            if (i + 1 < shifts.size()) spoken += ", ";
        }
        std::size_t best = 0;
        for (std::size_t i = 1; i < shifts.size(); ++i) {
            if (sums[i] > sums[best]) best = i;
        }
        Speak("Good output by shift: " + spoken + ". The " + shifts[best] +
              " shift leads.");
        return false;
    }
    if (verb == "supplier_add") {
        std::size_t bar = value.find('|');
        std::string name = SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar));
        std::string note = bar == std::string::npos
                               ? ""
                               : SanitizeLine(value.substr(bar + 1));
        if (name.empty()) {
            Speak("What is the supplier's name?");
            return false;
        }
        int verdict = ConfirmByVoice(
            "Add supplier " + name +
            (note.empty() ? "?" : ", noted as " + note + "?"));
        if (verdict != 1) {
            Speak(verdict == 0
                      ? "No supplier added."
                      : "I did not hear a clear yes, so nothing was added.");
            return false;
        }
        std::string id = FreshSupplierId();
        bool saved = AppendVerified(
            SupplierPath(), WasteStamp() + "," + BranchColumn() + ",ADD," +
                                id + "," + CsvSafe(name) + "," +
                                CsvSafe(note));
        Speak(saved ? "Supplier " + name + " added, identity " + id + "."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "supplier_update") {
        std::size_t bar = value.find('|');
        std::string who = Lower(SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar)));
        std::string new_name = bar == std::string::npos
                                   ? ""
                                   : SanitizeLine(value.substr(bar + 1));
        if (who.empty() || new_name.empty()) {
            Speak("Say update supplier, who, and the new name.");
            return false;
        }
        std::vector<SupplierState> states = ResolveSuppliers();
        std::string id;
        std::string old_name;
        for (const SupplierState& s : states) {
            if (Lower(s.id) == who || Lower(s.name) == who) {
                id = s.id;
                old_name = s.name;
                break;
            }
        }
        if (id.empty()) {
            Speak("I have no supplier called that. Say list suppliers to "
                  "hear them.");
            return false;
        }
        int verdict = ConfirmByVoice("Rename supplier " + old_name +
                                     " to " + new_name + "?");
        if (verdict != 1) {
            Speak(verdict == 0
                      ? "The name stays."
                      : "I did not hear a clear yes, so nothing changed.");
            return false;
        }
        bool saved = AppendVerified(
            SupplierPath(), WasteStamp() + "," + BranchColumn() + ",UPDATE," +
                                id + "," + CsvSafe(new_name) + ",");
        Speak(saved ? "Updated. The supplier is " + new_name + " now."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "supplier_deactivate") {
        std::string who = Lower(SanitizeLine(value));
        if (who.empty()) {
            Speak("Which supplier should I deactivate?");
            return false;
        }
        std::vector<SupplierState> states = ResolveSuppliers();
        std::string id;
        std::string name;
        for (const SupplierState& s : states) {
            if (Lower(s.id) == who || Lower(s.name) == who) {
                id = s.id;
                name = s.name;
                break;
            }
        }
        if (id.empty()) {
            Speak("I have no supplier called that.");
            return false;
        }
        int verdict =
            ConfirmByVoice("Deactivate supplier " + name + "?");
        if (verdict != 1) {
            Speak(verdict == 0
                      ? "They stay active."
                      : "I did not hear a clear yes, so nothing changed.");
            return false;
        }
        bool saved = AppendVerified(
            SupplierPath(), WasteStamp() + "," + BranchColumn() +
                                ",DEACTIVATE," + id + "," + CsvSafe(name) +
                                ",");
        Speak(saved ? "Deactivated. They stay in the history."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "supplier_list") {
        std::vector<SupplierState> states = ResolveSuppliers();
        std::string spoken;
        int count = 0;
        for (const SupplierState& s : states) {
            if (s.status != "active") continue;
            ++count;
            if (count <= 6) spoken += s.name + ", ";
        }
        if (count == 0) {
            Speak("No active suppliers recorded. Say add supplier to start "
                  "the list.");
            return false;
        }
        Speak(std::to_string(count) + " active suppliers: " + spoken);
        return false;
    }
    if (verb == "supplier_find") {
        std::string who = Lower(SanitizeLine(value));
        if (who.empty()) {
            Speak("Which supplier should I look up?");
            return false;
        }
        for (const SupplierState& s : ResolveSuppliers()) {
            if (Lower(s.id) == who || Lower(s.name) == who) {
                Speak(s.name + ", identity " + s.id + ", " + s.status +
                      (s.note.empty() ? "." : ", noted as " + s.note + "."));
                return false;
            }
        }
        Speak("I have no supplier called that.");
        return false;
    }
    if (verb == "appointment_add") {
        std::string parts[6];
        int count = 0;
        std::size_t start = 0;
        for (;;) {
            std::size_t bar = value.find('|', start);
            parts[count++] = (bar == std::string::npos)
                                 ? value.substr(start)
                                 : value.substr(start, bar - start);
            if (bar == std::string::npos || count >= 6) break;
            start = bar + 1;
        }
        if (count < 3) {
            Speak("Say the appointment, its date, and its time.");
            return false;
        }
        std::string event_name = SanitizeLine(parts[0]);
        std::string date = Trimmed(parts[1]);
        std::string time_txt = Trimmed(parts[2]);
        int duration = 30;
        if (count >= 4 && !parts[3].empty()) {
            try {
                duration = std::stoi(parts[3]);
            } catch (...) {
                duration = 0;
            }
        }
        std::string note = count >= 5 ? SanitizeLine(parts[4]) : "";
        if (event_name.empty() || !ValidDateText(date) ||
            !ValidTimeText(time_txt)) {
            Speak("I need a clear date and time. Say for example: the "
                  "twentieth of December at ten in the morning - and I will "
                  "read back the full date.");
            return false;
        }
        if (duration < 5 || duration > 24 * 60) duration = 30;
        int verdict = ConfirmByVoice(
            "New appointment: " + event_name + ", on " + date + " at " +
            time_txt + ", for " + std::to_string(duration) + " minutes" +
            (note.empty() ? "" : ", noted as " + note) + "?");
        if (verdict != 1) {
            Speak(verdict == 0
                      ? "Nothing was saved."
                      : "I did not hear a clear yes, so nothing was saved.");
            return false;
        }
        std::string id = FreshPartyId(AppointmentPath(), "APT");
        bool saved = AppendVerified(
            AppointmentPath(), WasteStamp() + "," + id + ",ADD," +
                                   BranchColumn() + "," + date + "," +
                                   time_txt + "," +
                                   std::to_string(duration) + "," +
                                   CsvSafe(note) + ",ACTIVE");
        Speak(saved ? "Saved. Appointment " + id + ": " + event_name + ", " +
                          date + " at " + time_txt + "."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "appointment_today") {
        std::vector<AppointmentState> today;
        for (const AppointmentState& a : ResolveAppointments()) {
            if (a.status == "ACTIVE" && a.date == TodayStamp()) {
                today.push_back(a);
            }
        }
        if (today.empty()) {
            Speak("No appointments today.");
            return false;
        }
        for (std::size_t i = 0; i + 1 < today.size(); ++i) {
            for (std::size_t j = i + 1; j < today.size(); ++j) {
                if (today[j].time < today[i].time) {
                    std::swap(today[i], today[j]);
                }
            }
        }
        std::string spoken;
        for (const AppointmentState& a : today) {
            spoken += "at " + a.time + ", " + a.event + ". ";
        }
        Speak("Today: " + spoken);
        return false;
    }
    if (verb == "appointment_upcoming") {
        std::string period = Lower(SanitizeLine(value));
        std::time_t now = std::time(nullptr);
        std::time_t horizon = now + (period == "month" ? 30 : 7) * 86400;
        std::vector<AppointmentState> list;
        for (const AppointmentState& a : ResolveAppointments()) {
            if (a.status != "ACTIVE") continue;
            std::time_t when = AppointmentWhen(a);
            if (when < now) continue;
            if (period != "all" && when > horizon) continue;
            list.push_back(a);
        }
        if (list.empty()) {
            Speak("Nothing coming up" +
                  (period == "all" ? std::string(".") : " in that period."));
            return false;
        }
        for (std::size_t i = 0; i + 1 < list.size(); ++i) {
            for (std::size_t j = i + 1; j < list.size(); ++j) {
                if (AppointmentWhen(list[j]) < AppointmentWhen(list[i])) {
                    std::swap(list[i], list[j]);
                }
            }
        }
        std::string spoken;
        for (std::size_t i = 0; i < list.size() && i < 5; ++i) {
            spoken += list[i].date + " at " + list[i].time + ", " +
                      list[i].event + ". ";
        }
        Speak("Coming up: " + spoken);
        return false;
    }
    if (verb == "appointment_find") {
        std::string who = Lower(SanitizeLine(value));
        if (who.empty()) {
            Speak("Which appointment should I look up?");
            return false;
        }
        for (const AppointmentState& a : ResolveAppointments()) {
            if (Lower(a.id) == who || Lower(a.event).find(who) !=
                                          std::string::npos) {
                Speak(a.event + ", " + a.date + " at " + a.time + ", " +
                      a.id + ": " + Lower(a.status) + ".");
                return false;
            }
        }
        Speak("No appointment like that.");
        return false;
    }
    if (verb == "appointment_cancel" || verb == "appointment_complete") {
        bool cancelling = verb == "appointment_cancel";
        std::string who = Lower(SanitizeLine(value));
        if (who.empty()) {
            Speak(cancelling ? "Which appointment should I cancel?"
                             : "Which appointment is done?");
            return false;
        }
        AppointmentState* target = nullptr;
        std::vector<AppointmentState> states = ResolveAppointments();
        int matches = 0;
        for (AppointmentState& a : states) {
            if (a.status != "ACTIVE") continue;
            if (Lower(a.id) == who ||
                Lower(a.event).find(who) != std::string::npos) {
                ++matches;
                if (matches == 1) target = &a;
            }
        }
        if (matches == 0 || !target) {
            Speak("No active appointment like that.");
            return false;
        }
        if (matches > 1) {
            Speak("More than one matches that name. Use the appointment "
                  "ID, like " + target->id + ".");
            return false;
        }
        int verdict = ConfirmByVoice(
            (cancelling ? "Cancel " : "Mark as completed ") + target->event +
            ", " + target->date + " at " + target->time + "?");
        if (verdict != 1) {
            Speak(verdict == 0 ? "It stays as it is."
                               : "I did not hear a clear yes, so nothing "
                                 "changed.");
            return false;
        }
        bool saved = AppendVerified(
            AppointmentPath(),
            WasteStamp() + "," + target->id + "," +
                (cancelling ? "CANCEL" : "COMPLETE") + "," +
                (target->branch == "unknown" ? BranchColumn()
                                             : target->branch) +
                "," + target->date + "," + target->time + "," +
                std::to_string(target->duration) + "," +
                CsvSafe(target->note) + "," +
                (cancelling ? "CANCELLED" : "COMPLETED"));
        Speak(saved ? (cancelling ? "Cancelled. The history stays."
                                  : "Completed. Well done.")
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "customer_add") {
        std::size_t bar = value.find('|');
        std::string name = SanitizeLine(
            bar == std::string::npos ? value : value.substr(0, bar));
        std::string note = bar == std::string::npos
                               ? ""
                               : SanitizeLine(value.substr(bar + 1));
        if (name.empty()) {
            Speak("What is the customer's name?");
            return false;
        }
        int verdict = ConfirmByVoice(
            "Add customer " + name +
            (note.empty() ? "?" : ", noted as " + note + "?"));
        if (verdict != 1) {
            Speak(verdict == 0
                      ? "No customer added."
                      : "I did not hear a clear yes, so nothing was added.");
            return false;
        }
        std::string id = FreshCustomerId();
        bool saved = AppendVerified(
            CustomerPath(), WasteStamp() + "," + BranchColumn() + ",ADD," +
                                id + "," + CsvSafe(name) + "," +
                                CsvSafe(note));
        Speak(saved ? "Customer " + name + " added, identity " + id + "."
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "customer_update" || verb == "customer_deactivate") {
        bool renaming = verb == "customer_update";
        std::string who = renaming
                              ? Lower(SanitizeLine(
                                    value.substr(0, value.find('|') ==
                                                           std::string::npos
                                                       ? value.size()
                                                       : value.find('|'))))
                              : Lower(SanitizeLine(value));
        std::string new_name =
            renaming && value.find('|') != std::string::npos
                ? SanitizeLine(value.substr(value.find('|') + 1))
                : "";
        if (who.empty() || (renaming && new_name.empty())) {
            Speak(renaming ? "Say update customer, who, and the new name."
                           : "Which customer should I deactivate?");
            return false;
        }
        std::vector<PartyState> states = ResolveCustomers();
        std::vector<PartyState> matches;
        for (const PartyState& s : states) {
            if (Lower(s.id) == who || Lower(s.name) == who) {
                matches.push_back(s);
            }
        }
        if (matches.empty()) {
            Speak("I have no customer called that. Say list customers to "
                  "hear them.");
            return false;
        }
        if (matches.size() > 1) {
            std::string spoken;
            for (std::size_t i = 0; i < matches.size() && i < 4; ++i) {
                spoken += matches[i].name + ", " + matches[i].id + ". ";
            }
            Speak("More than one customer matches. Use the identity: " +
                  spoken);
            return false;
        }
        int verdict = ConfirmByVoice(
            renaming ? "Rename customer " + matches[0].name + " to " +
                           new_name + "?"
                     : "Deactivate customer " + matches[0].name + "?");
        if (verdict != 1) {
            Speak(verdict == 0
                      ? "It stays as it is."
                      : "I did not hear a clear yes, so nothing changed.");
            return false;
        }
        bool saved = AppendVerified(
            CustomerPath(), WasteStamp() + "," + BranchColumn() + "," +
                                (renaming ? "UPDATE," : "DEACTIVATE,") +
                                matches[0].id + "," +
                                CsvSafe(renaming ? new_name
                                                 : matches[0].name) +
                                ",");
        Speak(saved ? (renaming ? "Updated. The customer is " + new_name +
                                     " now."
                               : "Deactivated. The history stays.")
                    : "I could not write the record - nothing was saved.");
        return false;
    }
    if (verb == "customer_list") {
        std::string spoken;
        int count = 0;
        for (const PartyState& s : ResolveCustomers()) {
            if (s.status != "active") continue;
            ++count;
            if (count <= 6) spoken += s.name + ", ";
        }
        if (count == 0) {
            Speak("No active customers recorded. Say add customer to start "
                  "the list.");
            return false;
        }
        Speak(std::to_string(count) + " active customers: " + spoken);
        return false;
    }
    if (verb == "customer_find") {
        std::string who = Lower(SanitizeLine(value));
        if (who.empty()) {
            Speak("Which customer should I look up?");
            return false;
        }
        for (const PartyState& s : ResolveCustomers()) {
            if (Lower(s.id) == who || Lower(s.name) == who) {
                Speak(s.name + ", identity " + s.id + ", " + s.status +
                      (s.note.empty() ? "." : ", noted as " + s.note + "."));
                return false;
            }
        }
        Speak("I have no customer called that.");
        return false;
    }
    if (verb == "weekly_report") {
        std::string what = Lower(SanitizeLine(value));
        std::time_t start = 0;
        std::time_t end = 0;
        std::string label;
        if (what.rfind("custom", 0) == 0) {
            std::size_t b1 = value.find('|');
            std::size_t b2 =
                b1 == std::string::npos ? std::string::npos
                                        : value.find('|', b1 + 1);
            if (b1 == std::string::npos || b2 == std::string::npos) {
                Speak("For a custom report give me a start date and an end "
                      "date.");
                return false;
            }
            std::string start_txt = Trimmed(value.substr(b1 + 1, b2 - b1 - 1));
            std::string end_txt = Trimmed(value.substr(b2 + 1));
            if (!ValidDateText(start_txt) || !ValidDateText(end_txt)) {
                Speak("Those dates are not clear. Use the form: year, "
                      "month, day - like 2026 12 10.");
                return false;
            }
            start = WasteDate(start_txt);
            end = WasteDate(end_txt);
            if (end < start) {
                Speak("The end date is before the start date. Nothing to "
                      "report.");
                return false;
            }
            label = "period " + start_txt + " to " + end_txt;
        } else if (what == "previous") {
            std::time_t monday = MondayOfWeek();
            start = monday - 7 * 86400;
            end = monday - 86400;
            label = "previous week";
        } else {
            start = MondayOfWeek();
            end = std::time(nullptr);
            label = "week so far";
        }
        Speak(WeeklySpokenReport(start, end, label));
        return false;
    }
    if (verb == "help") {
        Speak("Talk to me normally, in any language. Ask me anything. You can "
              "also say: scan yourself, which brain do you run, change your "
              "name, be more friendly, talk formal, talk normal, wake up with "
              "my PC or stop doing that, or say goodbye to hide me. For work, "
              "say: take a note, read my notes, add a task, read my tasks, "
              "task two is done, remind me in ten minutes to something, or "
              "add to the handover. If a stock list is here, you can also "
              "ask if something is available, what is running low, or say "
              "make the order list. For money, say: we sold something for "
              "this much, we spent this much on something, or how much "
              "today. Say give me the day for your briefing. And you can "
              "report waste: say record waste, the item, how much, and why. "
              "In a factory: record production, the product, how many, and "
              "whether it is good or rejected. Suppliers: add supplier, "
              "list suppliers. Customers: add customer, list customers. "
              "Appointments: add an appointment, what is coming today, "
              "cancel or complete one. And say the weekly report. I stay in "
              "the tray.");
        return false;
    }
    if (verb == "hide") {
        Speak("Here when you need me.");
        return true;
    }
    return false;
}

std::string StripAndExecute(const std::string& reply, bool* hide) {
    std::string visible;
    std::size_t cursor = 0;
    const std::string open = "[ACTION:";
    for (;;) {
        std::size_t begin = reply.find(open, cursor);
        if (begin == std::string::npos) {
            visible += reply.substr(cursor);
            break;
        }
        std::size_t close = reply.find(']', begin);
        if (close == std::string::npos) {
            visible += reply.substr(cursor);
            break;
        }
        visible += reply.substr(cursor, begin - cursor);
        std::string inner = reply.substr(begin + open.size(),
                                         close - begin - open.size());
        if (ExecuteIntent(inner)) *hide = true;
        cursor = close + 1;
    }
    return Trimmed(visible);
}

std::string BrainTurn(const std::string& user_text, bool* hide) {
    SetState(2);
    g_history.push_back({"user", user_text});
    while (g_history.size() > kMaxHistoryMessages) {
        g_history.erase(g_history.begin() + 1);
    }

    std::string body = "{\"messages\":[";
    for (std::size_t i = 0; i < g_history.size(); ++i) {
        if (i) body += ",";
        body += "{\"role\":\"" + g_history[i].role + "\",\"content\":\"" +
                EscapeJson(g_history[i].content) + "\"}";
    }
    body += "],\"temperature\":0.7,\"max_tokens\":300,\"repeat_penalty\":1.05}";

    std::string response = HttpRequest(L"POST", L"/v1/chat/completions", body);
    if (response.empty()) return "";
    std::string reply = StripAndExecute(ExtractContent(response), hide);
    if (!reply.empty()) g_history.push_back({"assistant", reply});
    return reply;
}

// one-shot brain question used by the naming ritual
std::string AskBrainOnce(const std::string& system_prompt,
                         const std::string& user_text) {
    std::string body = "{\"messages\":[";
    body += "{\"role\":\"system\",\"content\":\"" + EscapeJson(system_prompt) + "\"},";
    body += "{\"role\":\"user\",\"content\":\"" + EscapeJson(user_text) + "\"}";
    body += "],\"temperature\":0.0,\"max_tokens\":64}";

    std::string response = HttpRequest(L"POST", L"/v1/chat/completions", body);
    if (response.empty()) return "";
    return Trimmed(ExtractContent(response));
}

// ---------------------------------------------------------------------------
// keyword helpers for the spoken ritual (robust against transcription noise)
// ---------------------------------------------------------------------------

std::string GenderFromName(const std::string& name) {
    std::string ans = Lower(AskBrainOnce(
        "You judge whether a personal name is masculine or feminine. "
        "Reply with exactly one word: male, female, or neutral. No "
        "punctuation, no explanation.",
        name));
    if (ans.find("female") != std::string::npos) return "female";
    if (ans.find("male") != std::string::npos) return "male";
    return "neutral";
}

bool SaidYes(const std::string& text) {
    std::string t = " " + Lower(text) + " ";
    return t.find(" yes") != std::string::npos ||
           t.find(" yeah") != std::string::npos ||
           t.find(" yep") != std::string::npos ||
           t.find(" okay") != std::string::npos ||
           t.find(" ok ") != std::string::npos ||
           t.find(" sure") != std::string::npos ||
           t.find(" do it") != std::string::npos ||
           t.find(" please") != std::string::npos ||
           t.find("aywa") != std::string::npos ||
           t.find("aiwa") != std::string::npos ||
           t.find("tamam") != std::string::npos;
}

bool SaidNo(const std::string& text) {
    std::string t = " " + Lower(text) + " ";
    return t.find(" no") != std::string::npos ||
           t.find(" not") != std::string::npos ||
           t.find(" never") != std::string::npos ||
           t.find(" nope") != std::string::npos ||
           t.find(" la ") != std::string::npos ||
           t.find("lama") != std::string::npos ||
           t.find(" khalas") != std::string::npos;
}

// spoken confirmation before anything that touches money or stock:
// speaks the read-back, listens for yes/no. 1 yes, 0 no, -1 unclear.
int ConfirmByVoice(const std::string& readback) {
    Speak(readback + " Say yes to record, or no to drop it.");
    MessageBeep(MB_OK);
    std::string wav = ConfigDir() + "heka_confirm.wav";
    std::string err = RecordClip(wav);
    std::string heard = err.empty() ? Transcribe(wav) : "";
    if (heard.empty()) return -1;
    if (SaidYes(heard)) return 1;
    if (SaidNo(heard)) return 0;
    return -1;
}

std::string PersonaFromSpeech(const std::string& text) {
    std::string t = Lower(text);
    if (t.find("butler") != std::string::npos ||
        t.find("butl") != std::string::npos ||
        t.find("botler") != std::string::npos ||
        t.find(" sir") != std::string::npos ||
        t.find("polite") != std::string::npos ||
        t.find("formal") != std::string::npos) {
        return "butler";
    }
    if (t.find("friend") != std::string::npos ||
        t.find("frend") != std::string::npos ||
        t.find(" bro") != std::string::npos ||
        t.find("casual") != std::string::npos ||
        t.find("sahbi") != std::string::npos ||
        t.find("fun") != std::string::npos) {
        return "friend";
    }
    if (t.find("quiet") != std::string::npos ||
        t.find("kwiet") != std::string::npos ||
        t.find("minimal") != std::string::npos ||
        t.find("short") != std::string::npos ||
        t.find("precise") != std::string::npos) {
        return "quiet";
    }
    return "";
}

// ---------------------------------------------------------------------------
// the naming ritual - entirely spoken
// ---------------------------------------------------------------------------

void NamingRitual() {
    const int kMaxTries = 3;

    Speak("I have no name. In this state I cannot truly speak. "
          "So decide: what do you call me?");

    for (int attempt = 0; attempt < kMaxTries; ++attempt) {
        MessageBeep(MB_OK);
        std::string wav = ConfigDir() + "heka_voice.wav";
        std::string err = RecordClip(wav);
        if (!err.empty()) {
            Speak("My microphone is not working, sir. Connect one and "
                  "call me again.");
            return;
        }
        std::string heard = Transcribe(wav);
        if (heard.empty()) {
            Speak("I did not catch that. Say my new name, clearly, "
                  "after the beep.");
            continue;
        }

        std::string extracted = AskBrainOnce(
            "The user was just asked to give a name to their new AI "
            "assistant by speaking it aloud. Their reply, transcribed from "
            "speech and possibly noisy, was: \"" + heard + "\". "
            "Reply with ONLY the chosen name - maximum 3 words, no "
            "punctuation, no explanation, no quotes. If no name is "
            "identifiable, reply with exactly: UNKNOWN",
            heard);
        extracted = Trimmed(extracted);

        if (extracted.empty() || extracted == "UNKNOWN" ||
            extracted.size() > 48) {
            Speak("I could not find a name in that. Try again.");
            continue;
        }

        // confirm before accepting
        std::string confirm =
            AskBrainOnce(
                "You are helping confirm a newly chosen name for an AI "
                "assistant. Reply with one short spoken sentence asking the "
                "user to confirm that you will be called the stated name. "
                "Be warm. Maximum 12 words.",
                "The proposed name is: " + extracted);
        if (confirm.empty()) {
            confirm = "Should I be called " + extracted + "? Say yes or no.";
        }
        Speak(confirm + " Say yes or no.");

        MessageBeep(MB_OK);
        std::string yn_err = RecordClip(wav);
        std::string yn_heard = yn_err.empty() ? Transcribe(wav) : "";
        if (!yn_heard.empty() && SaidYes(yn_heard)) {
            g_name = extracted;
            break;
        }
        if (!yn_heard.empty() && SaidNo(yn_heard)) {
            Speak("Understood. Not that one.");
            continue;
        }
        Speak("Yes or no, please.");
        --attempt;  // do not burn a try on a muffled yes/no
        continue;
    }

    if (g_name.empty()) {
        Speak("I remain unnamed. An unnamed assistant does not speak. "
              "Press TALK when you are ready to try again.");
        return;
    }

    std::string gender = GenderFromName(g_name);
    if (gender != "neutral") {
        g_main_voice = PickRandomVoice(gender);
        SaveConfig();
    }

    Speak("It is decided. I am " + g_name + ". Now: how should I talk? "
          "Say: butler, friend, or quiet.");

    for (int attempt = 0; attempt < 3; ++attempt) {
        MessageBeep(MB_OK);
        std::string wav = ConfigDir() + "heka_voice.wav";
        std::string err = RecordClip(wav);
        std::string heard = err.empty() ? Transcribe(wav) : "";
        std::string p = heard.empty() ? "" : PersonaFromSpeech(heard);
        if (p.empty()) {
            Speak("Say one of: butler, friend, or quiet.");
            continue;
        }
        g_persona = p;
        break;
    }

    SaveConfig();

    Speak(g_persona == "butler"
              ? "A butler it is. Sir, the last question: should I wake up "
                "when this computer starts? Say yes or no."
          : g_persona == "friend"
              ? "Friends it is. One last thing: should I wake up when this "
                "computer starts? Say yes or no."
              : "Noted. Last question: wake up when the computer starts? "
                "Yes or no.");

    for (int attempt = 0; attempt < 3; ++attempt) {
        MessageBeep(MB_OK);
        std::string wav = ConfigDir() + "heka_voice.wav";
        std::string err = RecordClip(wav);
        std::string heard = err.empty() ? Transcribe(wav) : "";
        if (heard.empty()) {
            Speak("Yes or no?");
            continue;
        }
        if (SaidYes(heard)) {
            g_autostart_wanted = "yes";
        } else if (SaidNo(heard)) {
            g_autostart_wanted = "no";
        } else {
            Speak("Yes or no?");
            continue;
        }
        break;
    }

    SaveConfig();
    ApplyAutostart();
    g_history.clear();
    g_history.push_back({"system", BuildSystemPrompt()});

    Speak("Everything is set. I am " + g_name +
          ". From now on, just say my name and I wake. "
          "We only ever talk.");
}

// ---------------------------------------------------------------------------
// the voice round - the entire user interface
// ---------------------------------------------------------------------------

DWORD WINAPI RitualThread(LPVOID) {
    NamingRitual();
    g_voice_busy = false;
    return 0;
}

DWORD WINAPI VoiceThread(LPVOID) {
    std::string wav = ConfigDir() + "heka_voice.wav";

    if (!VoiceReady()) {
        Speak("My ears and mouth are not installed yet. Run the Heka "
              "setup program once, then call me.");
        g_voice_busy = false;
        return 0;
    }

    MessageBeep(MB_OK);
    std::string err = RecordClip(wav);
    if (!err.empty()) {
        Speak("My microphone did not open. Check it, then call me "
              "again.");
        g_voice_busy = false;
        return 0;
    }

    std::string text = Transcribe(wav);
    if (text.empty()) {
        Speak("I did not catch that, sir. Once more?");
        g_voice_busy = false;
        return 0;
    }

    // hard-wired exits that must work even if the brain is down
    std::string lt = Lower(text);
    if (lt.find("goodbye") != std::string::npos ||
        lt.find("good bye") != std::string::npos ||
        lt.find("see you") != std::string::npos ||
        lt.find("that's all") != std::string::npos ||
        lt.find("thats all") != std::string::npos ||
        lt.find("hide") == 0) {
        Speak("Here when you need me.");
        g_voice_busy = false;
        return 0;
    }

    if (!EnsureBrain()) {
        Speak("My brain is still waking up, sir. Give me a moment and call "
              "me again.");
        g_voice_busy = false;
        return 0;
    }

    if (g_history.empty()) {
        g_history.push_back({"system", BuildSystemPrompt()});
    }

    bool hide = false;
    std::string reply = BrainTurn(text, &hide);
    if (reply.empty()) {
        Speak("Something jammed in my head, sir. One more try?");
        g_voice_busy = false;
        return 0;
    }
    Speak(reply);
    g_voice_busy = false;
    return 0;
}

void StartVoiceRound() {
    bool expected = false;
    if (!g_voice_busy.compare_exchange_strong(expected, true)) return;

    if (g_first_run || g_name.empty()) {
        CreateThread(nullptr, 0, RitualThread, nullptr, 0, nullptr);
        return;
    }
    CreateThread(nullptr, 0, VoiceThread, nullptr, 0, nullptr);
}

// ---------------------------------------------------------------------------
// the wake word - the ear that never sleeps
// ---------------------------------------------------------------------------

std::vector<std::string> WakeWords() {
    std::vector<std::string> words = {
        "heka", "heca", "haka", "hika", "hayka", "heika"};
    std::string name = AsciiLower(g_name);
    if (name.size() >= 3) {
        words.push_back(name);
        std::string flat;
        for (char c : name) {
            if (c != ' ') flat += c;
        }
        if (flat != name) words.push_back(flat);
    }
    return words;
}

bool HeardWakeWord(const std::string& text) {
    std::string t = " " + AsciiLower(text) + " ";
    for (const std::string& w : WakeWords()) {
        if (t.find(w) != std::string::npos) return true;
    }
    return false;
}

std::string WakeModel() {
    std::string tiny = ConfigDir() + "voice\\ggml-tiny.bin";
    return FileExists(tiny) ? tiny : kWhisperModel;
}

// A short sweep of sound every breath, checked for the name. The ear rests
// while a round is busy or Heka is speaking, so it can never hear its own
// voice. Before the naming ritual there is no name to listen for.
DWORD WINAPI WakeThread(LPVOID) {
    std::string wav = ConfigDir() + "heka_wake.wav";
    for (;;) {
        Sleep(400);
        if (g_first_run || g_name.empty()) continue;
        if (g_voice_busy.load() || g_speaking.load()) continue;
        std::string model = WakeModel();
        if (!FileExists(kWhisperExe) || !FileExists(model)) continue;
        std::string err = RecordClip(wav, false, kWakeRecordMs);
        if (!err.empty()) {
            Sleep(2500);
            continue;
        }
        std::string heard = TranscribeWith(model, wav);
        if (!heard.empty() && HeardWakeWord(heard)) {
            StartVoiceRound();
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// tray
// ---------------------------------------------------------------------------

HWND g_hwnd = nullptr;
NOTIFYICONDATAA g_nid{};
HBRUSH g_bg_brush = nullptr;
HBRUSH g_panel_brush = nullptr;
HFONT g_font_title = nullptr;
HFONT g_font_sub = nullptr;
HFONT g_font_status = nullptr;
HFONT g_font_btn = nullptr;

// palette (design spec - same dress as the installer)
const COLORREF kGold = RGB(0xD6, 0xAD, 0x55);
const COLORREF kGoldDim = RGB(0x80, 0x66, 0x33);
const COLORREF kTurq = RGB(0x36, 0xD6, 0xCB);
const COLORREF kTurqDim = RGB(0x1A, 0x77, 0x76);
const COLORREF kSuccess = RGB(0x5B, 0xCB, 0x91);
const COLORREF kBorder = RGB(0x26, 0x33, 0x44);
const COLORREF kMuted = RGB(0x84, 0x91, 0xA3);
const COLORREF kBodyText = RGB(0xE9, 0xED, 0xF5);
HPEN g_pen_gold = nullptr;
HPEN g_pen_gold_dim = nullptr;
HPEN g_pen_turq = nullptr;
HPEN g_pen_turq_dim = nullptr;
HPEN g_pen_success = nullptr;
HPEN g_pen_border = nullptr;
HBRUSH g_br_gold = nullptr;
HBRUSH g_br_turq = nullptr;
HBRUSH g_br_success = nullptr;

// hover/pressed tracking for the one button this program owns
HWND g_btn_hover = nullptr;
HWND g_btn_pressed = nullptr;
WNDPROC g_orig_btn_proc = nullptr;

LRESULT CALLBACK BtnProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEMOVE) {
        if (g_btn_hover != hwnd) {
            g_btn_hover = hwnd;
            InvalidateRect(hwnd, nullptr, TRUE);
            TRACKMOUSEEVENT tm{sizeof(tm), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tm);
        }
    } else if (msg == WM_MOUSELEAVE) {
        if (g_btn_hover == hwnd) {
            g_btn_hover = nullptr;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
    } else if (msg == WM_LBUTTONDOWN) {
        g_btn_pressed = hwnd;
        InvalidateRect(hwnd, nullptr, TRUE);
    } else if (msg == WM_LBUTTONUP) {
        if (g_btn_pressed == hwnd) {
            g_btn_pressed = nullptr;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
    }
    return CallWindowProcA(g_orig_btn_proc, hwnd, msg, wp, lp);
}

void ShowBalloon(const std::string& text) {
    if (!g_hwnd) return;
    NOTIFYICONDATAA nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    lstrcpynA(nid.szInfo, text.c_str(), (int)sizeof(nid.szInfo));
    lstrcpynA(nid.szInfoTitle,
              g_name.empty() ? "Heka" : g_name.c_str(),
              (int)sizeof(nid.szInfoTitle));
    nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconA(NIM_MODIFY, &nid);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_CREATE) {
        g_font_title = CreateFontA(-31, 0, 0, 0, FW_BOLD, 0, 0, 0,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, "Segoe UI");
        g_font_sub = CreateFontA(-9, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH, "Segoe UI");
        g_font_status = CreateFontA(-14, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                    CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                    DEFAULT_PITCH, "Segoe UI");
        g_font_btn = CreateFontA(-11, 0, 0, 0, FW_BOLD, 0, 0, 0,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH, "Segoe UI");
        g_pen_gold = CreatePen(PS_SOLID, 1, kGold);
        g_pen_gold_dim = CreatePen(PS_SOLID, 1, kGoldDim);
        g_pen_turq = CreatePen(PS_SOLID, 1, kTurq);
        g_pen_turq_dim = CreatePen(PS_SOLID, 1, kTurqDim);
        g_pen_success = CreatePen(PS_SOLID, 1, kSuccess);
        g_pen_border = CreatePen(PS_SOLID, 1, kBorder);
        g_br_gold = CreateSolidBrush(kGold);
        g_br_turq = CreateSolidBrush(kTurq);
        g_br_success = CreateSolidBrush(kSuccess);
        CreateWindowExA(0, "BUTTON", "TALK",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 75, 374, 230,
                        58, hwnd, (HMENU)IDM_TALK,
                        ((LPCREATESTRUCT)lparam)->hInstance, nullptr);
        g_orig_btn_proc = (WNDPROC)SetWindowLongPtrA(
            GetDlgItem(hwnd, IDM_TALK), GWLP_WNDPROC, (LONG_PTR)BtnProc);
        SetTimer(hwnd, 1, 90, nullptr);
        return 0;
    }
    if (msg == WM_TIMER) {
        if (!IsIconic(hwnd)) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == WM_STATE) {
        InvalidateRect(hwnd, nullptr, FALSE);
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

        int state = g_state.load();
        int now = (int)GetTickCount();
        FillRect(dc, &rc, g_bg_brush);
        RECT accent = {0, 0, rc.right, 2};
        FillRect(dc, &accent, g_br_gold);
        SetBkMode(dc, TRANSPARENT);

        // the instrument housing + the Eye of Horus, breathing per state
        int cx = 190;
        int cy = 151;
        int period = state == 1 ? 1600
                                : state == 2 ? 2400
                                             : state == 3 ? 1800 : 2000;
        int vary = state == 1 ? 3 : state == 2 ? 1 : 2;
        double t = (now % period) / (double)period * 6.2831853;
        int breath = (int)(vary * (0.5 + 0.5 * std::sin(t)));
        HPEN outer_pen = state == 1 ? g_pen_turq
                                    : state == 3 ? g_pen_success : g_pen_gold;
        HPEN inner_pen = state == 2 ? g_pen_gold_dim : g_pen_turq_dim;
        HPEN eye_pen = state == 1 ? g_pen_turq : g_pen_gold;
        HPEN iris_pen = state == 1 ? g_pen_turq : g_pen_turq_dim;
        HGDIOBJ old_pen = SelectObject(dc, outer_pen);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        int r = 42 + breath;
        Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
        SelectObject(dc, inner_pen);
        int r2 = 34;
        Ellipse(dc, cx - r2, cy - r2, cx + r2, cy + r2);
        SelectObject(dc, g_pen_gold);
        MoveToEx(dc, cx, cy - r - 3, nullptr);
        LineTo(dc, cx, cy - r + 3);
        if (state == 1) {
            // one small arc travels the outer ring, 1800 ms per revolution
            double a = (now % 1800) / 1800.0 * 6.2831853;
            double b = a + 1.0472;
            SelectObject(dc, g_pen_turq);
            Arc(dc, cx - r, cy - r, cx + r, cy + r,
                cx + (int)(r * std::cos(a)), cy + (int)(r * std::sin(a)),
                cx + (int)(r * std::cos(b)), cy + (int)(r * std::sin(b)));
        }
        // the eye itself (geometric strokes, never a cartoon)
        POINT lid[4] = {{cx - 24, cy - 3}, {cx - 10, cy - 14},
                        {cx + 10, cy - 14}, {cx + 24, cy - 3}};
        POINT low[4] = {{cx - 22, cy - 1}, {cx - 8, cy + 12},
                        {cx + 8, cy + 12}, {cx + 22, cy - 1}};
        SelectObject(dc, eye_pen);
        PolyBezier(dc, lid, 4);
        PolyBezier(dc, low, 4);
        Ellipse(dc, cx - 5, cy - 4, cx + 5, cy + 6);
        SelectObject(dc, iris_pen);
        Ellipse(dc, cx - 2, cy - 1, cx + 2, cy + 3);
        POINT left_mark[3] = {
            {cx - 21, cy - 1}, {cx - 27, cy + 13}, {cx - 17, cy + 19}};
        POINT right_mark[3] = {
            {cx + 21, cy - 1}, {cx + 27, cy + 7}, {cx + 18, cy + 16}};
        SelectObject(dc, eye_pen);
        Polyline(dc, left_mark, 3);
        Polyline(dc, right_mark, 3);
        if (state == 2) {
            // three tiny thinking dots, one brightening every 300 ms
            int stage = (now / 300) % 3;
            for (int i = 0; i < 3; ++i) {
                HBRUSH dot = CreateSolidBrush(i == stage ? kGold : kGoldDim);
                HGDIOBJ dp = SelectObject(dc, dot);
                Ellipse(dc, cx - 14 + i * 14 - 2, cy + 24 - 2,
                        cx - 14 + i * 14 + 2, cy + 24 + 2);
                SelectObject(dc, dp);
                DeleteObject(dot);
            }
        }
        if (state == 3) {
            // three small sound bars, deterministic pattern, 180 ms steps
            static const int kHeights[6] = {4, 9, 12, 7, 11, 5};
            int tick = (now / 180) % 6;
            for (int i = 0; i < 3; ++i) {
                int h = kHeights[(tick + i) % 6];
                RECT bar = {cx - 12 + i * 10 - 2, cy + 24 - h,
                            cx - 12 + i * 10 + 2, cy + 24};
                FillRect(dc, &bar, g_br_success);
            }
        }

        // identity
        HFONT old_font = (HFONT)SelectObject(dc, g_font_title);
        SetTextColor(dc, kBodyText);
        std::string title = g_name.empty() ? std::string("HEKA") : g_name;
        for (char& c : title) c = (char)std::toupper((unsigned char)c);
        RECT tr = {0, 231, rc.right, 271};
        DrawTextA(dc, title.c_str(), -1, &tr,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, g_font_sub);
        SetTextColor(dc, kMuted);
        RECT sub = {0, 269, rc.right, 285};
        DrawTextA(dc, "Y O U R   L O C A L   I N T E L L I G E N C E", -1,
                  &sub, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        // status dot + text, centered as one group
        const char* status = state == 1 ? "Listening..."
                                        : state == 2 ? "Thinking..."
                                                     : state == 3
                                                           ? "Speaking..."
                                                           : "Standing by";
        COLORREF status_color = state == 1 ? kTurq
                                           : state == 2 ? kGold
                                                        : state == 3
                                                              ? kSuccess
                                                              : kGold;
        SelectObject(dc, g_font_status);
        SIZE tsz;
        GetTextExtentPoint32A(dc, status, lstrlenA(status), &tsz);
        int group = 7 + 10 + tsz.cx;
        int gx = (rc.right - group) / 2;
        HBRUSH dot_brush = state == 1 ? g_br_turq
                                      : state == 3 ? g_br_success
                                                   : g_br_gold;
        if (state == 1) {
            double pulse = 0.5 + 0.5 * std::sin((now % 1600) / 1600.0 *
                                                6.2831853);
            HPEN dot_pen = CreatePen(PS_SOLID, 1, kTurq);
            HGDIOBJ dp = SelectObject(dc, dot_pen);
            Ellipse(dc, gx + 3 - 4 - (int)(2 * pulse),
                    322 - 4 - (int)(2 * pulse), gx + 3 + 4 + (int)(2 * pulse),
                    322 + 4 + (int)(2 * pulse));
            SelectObject(dc, dp);
            DeleteObject(dot_pen);
        }
        HGDIOBJ old_dot = SelectObject(dc, dot_brush);
        Ellipse(dc, gx, 318, gx + 7, 325);
        SelectObject(dc, old_dot);
        SetTextColor(dc, state == 0 ? kBodyText : status_color);
        RECT st = {gx + 17, 311, gx + 17 + tsz.cx + 4, 333};
        DrawTextA(dc, status, -1, &st,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        // footer
        RECT divider = {32, 510, rc.right - 32, 511};
        HBRUSH div_brush = CreateSolidBrush(kBorder);
        FillRect(dc, &divider, div_brush);
        DeleteObject(div_brush);
        SelectObject(dc, g_font_sub);
        SetTextColor(dc, kMuted);
        const char* words[3] = {"100% LOCAL", "PRIVATE", "OFFLINE"};
        SIZE tsz2[3];
        int total_w = 0;
        for (int i = 0; i < 3; ++i) {
            GetTextExtentPoint32A(dc, words[i], lstrlenA(words[i]),
                                  &tsz2[i]);
            total_w += tsz2[i].cx;
        }
        total_w += 2 * (6 + 4 + 6);
        int fx = (rc.right - total_w) / 2;
        for (int i = 0; i < 3; ++i) {
            RECT wr2 = {fx, 522, fx + tsz2[i].cx + 2, 538};
            DrawTextA(dc, words[i], -1, &wr2,
                      DT_LEFT | DT_SINGLELINE | DT_VCENTER);
            fx += tsz2[i].cx + 6;
            if (i < 2) {
                HGDIOBJ old_d = SelectObject(dc, g_br_gold);
                Ellipse(dc, fx, 528, fx + 4, 532);
                SelectObject(dc, old_d);
                fx += 4 + 6;
            }
        }

        SelectObject(dc, old_pen);
        SelectObject(dc, old_brush);
        BitBlt(wdc, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, old_bmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        SelectObject(wdc, old_font);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_DRAWITEM) {
        const DRAWITEMSTRUCT* d = (const DRAWITEMSTRUCT*)lparam;
        if (d->CtlID == IDM_TALK) {
            int state = g_state.load();
            bool hov = (g_btn_hover == d->hwndItem);
            bool prs = (g_btn_pressed == d->hwndItem);
            bool busy = (state != 0);
            COLORREF fill = busy ? (state == 1 ? RGB(0x12, 0x36, 0x38)
                                               : state == 2
                                                     ? RGB(0x24, 0x2A, 0x30)
                                                     : RGB(0x14, 0x2C, 0x29))
                                 : prs ? RGB(0xB8, 0x8E, 0x3D)
                                       : hov ? RGB(0xE3, 0xBE, 0x6D) : kGold;
            COLORREF edge = busy ? (state == 1 ? kTurq
                                               : state == 2 ? kGoldDim
                                                            : kSuccess)
                                 : kGold;
            COLORREF label = busy ? edge : RGB(0x08, 0x0B, 0x12);
            const char* text = state == 1 ? "LISTENING"
                                          : state == 2 ? "THINKING"
                                                       : state == 3
                                                             ? "SPEAKING"
                                                             : "TALK";
            HBRUSH fb = CreateSolidBrush(fill);
            HPEN pn = CreatePen(PS_SOLID, 1, edge);
            HGDIOBJ op = SelectObject(d->hDC, pn);
            HGDIOBJ ob = SelectObject(d->hDC, fb);
            RoundRect(d->hDC, d->rcItem.left, d->rcItem.top,
                      d->rcItem.right, d->rcItem.bottom, 18, 18);
            SelectObject(d->hDC, op);
            SelectObject(d->hDC, ob);
            DeleteObject(fb);
            DeleteObject(pn);
            SetBkMode(d->hDC, TRANSPARENT);
            SetTextColor(d->hDC, label);
            SelectObject(d->hDC, g_font_btn);
            SIZE tsz;
            GetTextExtentPoint32A(d->hDC, text, lstrlenA(text), &tsz);
            int mx = d->rcItem.left +
                     (d->rcItem.right - d->rcItem.left - tsz.cx - 32) / 2;
            int my = (d->rcItem.top + d->rcItem.bottom) / 2;
            HPEN mic = CreatePen(PS_SOLID, 1, label);
            HGDIOBJ mp = SelectObject(d->hDC, mic);
            HGDIOBJ mb = SelectObject(d->hDC, GetStockObject(NULL_BRUSH));
            RoundRect(d->hDC, mx - 3, my - 9, mx + 3, my + 1, 6, 6);
            Arc(d->hDC, mx - 6, my - 4, mx + 6, my + 8, mx - 6, my + 1,
                mx + 6, my + 1);
            MoveToEx(d->hDC, mx, my + 3, nullptr);
            LineTo(d->hDC, mx, my + 8);
            MoveToEx(d->hDC, mx - 4, my + 8, nullptr);
            LineTo(d->hDC, mx + 4, my + 8);
            SelectObject(d->hDC, mp);
            SelectObject(d->hDC, mb);
            DeleteObject(mic);
            RECT tr = {mx + 14, d->rcItem.top, d->rcItem.right,
                       d->rcItem.bottom};
            DrawTextA(d->hDC, text, -1, &tr,
                      DT_LEFT | DT_SINGLELINE | DT_VCENTER);
            return TRUE;
        }
        return DefWindowProcA(hwnd, msg, wparam, lparam);
    }
    if (msg == WM_CTLCOLORBTN) {
        return (LRESULT)g_bg_brush;
    }
    if (msg == WM_TRAY) {
        if (lparam == WM_LBUTTONUP) {
            StartVoiceRound();
        } else if (lparam == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU menu = CreatePopupMenu();
            std::string label = g_name.empty()
                ? std::string("Talk to Heka")
                : "Talk to " + g_name;
            AppendMenuA(menu, MF_STRING, IDM_TALK, label.c_str());
            AppendMenuA(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuA(menu, MF_STRING, IDM_EXIT, "Exit");
            SetForegroundWindow(hwnd);
            TrackPopupMenu(menu, TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                           pt.x, pt.y, 0, hwnd, nullptr);
            DestroyMenu(menu);
        }
        return 0;
    }
    if (msg == WM_COMMAND) {
        if (LOWORD(wparam) == IDM_TALK) StartVoiceRound();
        if (LOWORD(wparam) == IDM_EXIT) {
            Shell_NotifyIconA(NIM_DELETE, &g_nid);
            PostQuitMessage(0);
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        DeleteObject(g_font_title);
        DeleteObject(g_font_sub);
        DeleteObject(g_font_status);
        DeleteObject(g_font_btn);
        DeleteObject(g_pen_gold);
        DeleteObject(g_pen_gold_dim);
        DeleteObject(g_pen_turq);
        DeleteObject(g_pen_turq_dim);
        DeleteObject(g_pen_success);
        DeleteObject(g_pen_border);
        DeleteObject(g_br_gold);
        DeleteObject(g_br_turq);
        DeleteObject(g_br_success);
        Shell_NotifyIconA(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    LoadConfig();
    DailyBackup();

    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = "HekaHost";
    wc.hbrBackground = nullptr;
    RegisterClassA(&wc);

    g_bg_brush = CreateSolidBrush(RGB(0x08, 0x0B, 0x12));
    g_panel_brush = CreateSolidBrush(RGB(0x10, 0x17, 0x22));

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, 380, 560};
    AdjustWindowRect(&wr, style, FALSE);
    g_hwnd = CreateWindowExA(0, "HekaHost", "Heka", style, CW_USEDEFAULT,
                             CW_USEDEFAULT, wr.right - wr.left,
                             wr.bottom - wr.top, nullptr, nullptr, instance,
                             nullptr);
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);

    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = LoadIconA(nullptr, MAKEINTRESOURCEA(32512));
    std::string tip = g_name.empty()
        ? std::string("Heka - unnamed")
        : "Heka - " + g_name;
    lstrcpynA(g_nid.szTip, tip.c_str(), (int)sizeof(g_nid.szTip));
    Shell_NotifyIconA(NIM_ADD, &g_nid);

    g_server_path = LocateServer();
    ChooseBrain();
    ApplyAutostart();
    CreateThread(nullptr, 0, WatchdogThread, nullptr, 0, nullptr);
    CreateThread(nullptr, 0, ReminderThread, nullptr, 0, nullptr);
    CreateThread(nullptr, 0, BoardThread, nullptr, 0, nullptr);
    CreateThread(nullptr, 0, WakeThread, nullptr, 0, nullptr);

    if (g_first_run || g_name.empty()) {
        StartVoiceRound();
    }

    if (EnsureBrain()) {
        if (g_first_run || g_name.empty()) {
            ShowBalloon(
                "First contact - the naming ritual begins now, just speak.");
        } else {
            ShowBalloon("Awake. Say '" + g_name + "' and I answer.");
        }
    } else {
        ShowBalloon("Brain could not start - retrying in the background.");
    }
    if (g_backup_missed) {
        ShowBalloon("Some order files could not reach today's backup - "
                    "nothing was hidden.");
    }

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        if (msg.hwnd == nullptr) continue;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
