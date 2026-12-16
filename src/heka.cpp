// ============================================================================
//  Heka v1.0.0 - the open, offline, self-fitting AI for ordinary PCs
//
//  One rule above all: the machine decides nothing about who it serves.
//  The user names it. The user tunes its voice. The user grants it a place
//  at startup - or not. Everything else is engineering.
//
//  Engine overview
//    - DNA SCAN: reads the body it is born on (cores, RAM, disk, battery)
//      and fits its own capability to it: brain size, context depth, threads.
//    - NAMING RITUAL: first run asks the user for a name. There is no
//      default name. An unnamed assistant does not speak.
//    - PERSONA DIAL: butler / friend / quiet - chosen by the user, changeable.
//    - CONSENT: autostart is asked for, never taken.
//    - BRAIN: llama-server (llama.cpp) as a local process, no cloud, no keys.
//      If a better brain exists online and the body can carry it, it grows one.
// ============================================================================

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>

#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")

namespace {

constexpr wchar_t kHost[] = L"127.0.0.1";
constexpr INTERNET_PORT kPort = 8317;
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr int IDM_OPEN = 1001;
constexpr int IDM_EXIT = 1002;
constexpr int HOTKEY_CHAT = 1;          // Ctrl+Alt+J
constexpr std::size_t kMaxHistoryMessages = 30;

// ---------------------------------------------------------------------------
// configuration (soul.ini lives next to the exe)
// ---------------------------------------------------------------------------

std::string g_config_path;
std::string g_name;          // chosen by the user at the naming ritual
std::string g_persona = "butler";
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
    int battery_percent = -1;   // -1 = no battery (desktop)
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

std::string DnaLine(const Dna& d) {
    std::ostringstream ss;
    ss << d.cores << " cores, " << static_cast<int>(d.ram_total_gb)
       << " GB RAM (" << static_cast<int>(d.ram_avail_gb) << " free), "
       << static_cast<int>(d.disk_free_gb) << " GB disk free";
    if (d.battery_percent >= 0) {
        ss << ", battery " << d.battery_percent << "%"
           << (d.charging ? " (charging)" : "");
    } else {
        ss << ", AC power";
    }
    return ss.str();
}

bool Online() {
    DWORD flags = 0;
    return InternetGetConnectedState(&flags, 0) != 0;
}

// ---------------------------------------------------------------------------
// brain selection - capability fits the body, never the other way around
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

bool DownloadBrain(const std::string& url, const std::string& dest) {
    HRESULT hr = URLDownloadToFileA(nullptr, url.c_str(), dest.c_str(), 0, nullptr);
    return SUCCEEDED(hr) &&
           GetFileAttributesA(dest.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// The brain lives in brain\\ next to the exe, or (legacy) C:\\Max.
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
        // look for any brain already on the body
        WIN32_FIND_DATAA fd{};
        HANDLE h = FindFirstFileA((BrainDir() + "*.gguf").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            std::string fallback = BrainDir() + fd.cFileName;
            FindClose(h);
            unsigned long long mb = FileSizeMb(fallback);
            g_model = fallback;
            g_context = (mb >= 4500) ? 8192 : (mb >= 2000) ? 4096 : 2048;
            g_dna_note = "using the brain already on this body (" +
                         std::to_string(mb) + " MB)";
            return;
        }
        // nothing local: grow a brain if the world is reachable
        if (Online()) {
            std::string dest = BrainDir() + want->file;
            if (DownloadBrain(want->url, dest)) {
                g_model = dest;
                g_context = want->context;
                g_dna_note = "grew a " + std::to_string(static_cast<int>(want->approx_mb)) +
                             " MB brain to fit this body";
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
// the brain process
// ---------------------------------------------------------------------------

std::atomic<bool> g_regen_busy{false};

std::string RunCapture(const std::string& cmd) {
    std::string out;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE out_r = nullptr, out_w = nullptr;
    if (!CreatePipe(&out_r, &out_w, &sa, 0)) return "";
    SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = out_w;
    si.hStdError = out_w;
    PROCESS_INFORMATION pi{};
    std::string mutable_cmd = cmd;
    BOOL created = CreateProcessA(nullptr, &mutable_cmd[0], nullptr, nullptr,
                                  TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
                                  &si, &pi);
    CloseHandle(out_w);
    if (!created) {
        CloseHandle(out_r);
        return "";
    }
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(out_r, buf, sizeof(buf), &n, nullptr) && n > 0) {
        out.append(buf, n);
    }
    WaitForSingleObject(pi.hProcess, 60000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(out_r);
    return out;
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

// smaller brain transplant when the body is starving
void ShedWeight() {
    bool expected = false;
    if (!g_regen_busy.compare_exchange_strong(expected, true)) return;
    if (g_context > 2048) {
        RunCapture("taskkill /F /IM llama-server.exe");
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
                    // transplant: try any smaller local brain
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
// conversation
// ---------------------------------------------------------------------------

struct Message {
    std::string role;
    std::string content;
};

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
               "sarcastic. No honorifics, no stiffness. Tease lightly when "
               "deserved, care genuinely always.";
    } else if (g_persona == "quiet") {
        base = "Tone: minimal and precise. Short answers, no filler, no "
               "small talk, no exclamation marks. Respect shown through "
               "accuracy, not words.";
    } else {
        base = "Tone: a modern butler - polite, sharp, quietly witty. You "
               "address the user as 'sir'. Efficient but never cold.";
    }
    return "You are " + g_name +
           ", a fully local AI assistant running entirely on the user's own "
           "computer. You are offline-first: you never claim abilities you do "
           "not have, you never mention companies or other AIs, and you do "
           "not pretend to browse the web. " + base + " "
           "You are natively fluent in English and Egyptian Arabic. Mirror "
           "the user's language; if they write Arabic, use natural Egyptian "
           "colloquial (never stiff formal Arabic); if they mix, mix. "
           "Your replies are read on screen: keep them tight - usually 1 to 5 "
           "sentences, lists only when they truly help. For technical, math "
           "or planning questions, reason step by step first, then answer "
           "precisely.";
}

std::string BuildSystemPrompt() {
    return PersonaPrompt() +
           "\n\nCurrent date and time: " + NowStringForBrain() +
           "\nYour body (the machine you run on): " + DnaLine(ScanDna()) +
           "\nBrain: " + g_model + " (context " + std::to_string(g_context) + ")" +
           "\nWhen asked how you are doing or what you can do, answer from "
           "this body report honestly, in your own tone.";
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

std::string Trimmed(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\n' || s[a] == '\r' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\n' || s[b - 1] == '\r' ||
                     s[b - 1] == '\t' || s[b - 1] == '"' || s[b - 1] == '*')) --b;
    return s.substr(a, b - a);
}

std::string BrainTurn(std::vector<Message>& history) {
    std::string body = "{\"messages\":[";
    for (std::size_t i = 0; i < history.size(); ++i) {
        if (i) body += ",";
        body += "{\"role\":\"" + history[i].role + "\",\"content\":\"" +
                EscapeJson(history[i].content) + "\"}";
    }
    body += "],\"temperature\":0.7,\"max_tokens\":1024,\"repeat_penalty\":1.05}";

    std::string response = HttpRequest(L"POST", L"/v1/chat/completions", body);
    if (response.empty()) return "";
    std::string reply = ExtractContent(response);
    return Trimmed(reply);
}

// ---------------------------------------------------------------------------
// autostart - only ever with consent
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// the naming ritual - first contact
// ---------------------------------------------------------------------------

bool AskYesNo(const std::string& question) {
    std::cout << question << " [y/n]: ";
    std::string line;
    std::getline(std::cin, line);
    return !line.empty() && (line[0] == 'y' || line[0] == 'Y');
}

void NamingRitual() {
    std::cout <<
        "\n"
        "  ============================================\n"
        "   HEKA - first contact\n"
        "  ============================================\n"
        "   Before anything else: I have no name.\n"
        "   A name is not given by a factory. It is\n"
        "   given by the person who owns the machine.\n"
        "\n";

    while (g_name.empty()) {
        std::cout << "   What do you call me? : ";
        std::string line;
        std::getline(std::cin, line);
        g_name = Trimmed(line);
        if (g_name.size() > 32) g_name = g_name.substr(0, 32);
        if (g_name.empty()) {
            std::cout << "   I will not answer to nothing. Try again.\n";
        }
    }

    std::cout << "\n" << g_name << ": \"" << g_name << "\". Accepted.\n\n";
    std::cout <<
        "   How should I talk to you?\n"
        "     1) Butler  - polite, sharp, calls you sir\n"
        "     2) Friend  - casual, warm, a little sarcastic\n"
        "     3) Quiet   - minimal, precise, zero fluff\n"
        "   Choose 1-3 [1]: ";
    std::string line;
    std::getline(std::cin, line);
    if (line == "2") g_persona = "friend";
    else if (line == "3") g_persona = "quiet";
    else g_persona = "butler";

    std::cout << "\n";
    Dna d = ScanDna();
    std::cout <<
        "   Reading the body I was born on...\n"
        "   ----------------------------------\n"
        "   " << DnaLine(d) << "\n";

    g_autostart_wanted = AskYesNo(
        "   Wake up automatically when this PC starts?") ? "yes" : "no";

    SaveConfig();
    std::cout <<
        "\n"
        "   Saved. You can change anything later:\n"
        "   /name, /persona, /autostart, /scan, /help\n"
        "  ============================================\n\n";
}

// ---------------------------------------------------------------------------
// tray
// ---------------------------------------------------------------------------

HWND g_hwnd = nullptr;
NOTIFYICONDATAA g_nid{};
std::atomic<bool> g_chat_open{false};

void ShowBalloon(const std::string& text) {
    if (!g_hwnd) return;
    NOTIFYICONDATAA nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    lstrcpynA(nid.szInfo, text.c_str(), (int)sizeof(nid.szInfo));
    lstrcpynA(nid.szInfoTitle, g_name.c_str(), (int)sizeof(nid.szInfoTitle));
    nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconA(NIM_MODIFY, &nid);
}

// ---------------------------------------------------------------------------
// chat session
// ---------------------------------------------------------------------------

void RunChat() {
    AllocConsole();
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    freopen("CONOUT$", "w", stdout);
    freopen("CONIN$", "r", stdin);

    if (g_first_run || g_name.empty()) {
        NamingRitual();
        g_first_run = false;
    }

    std::cout <<
        "  " << g_name << " | persona: " << g_persona
             << " | brain: " << g_model << "\n"
        "  body: " << DnaLine(ScanDna()) << "\n"
        "  " << g_dna_note << "\n"
        "  Ctrl+Alt+J any time. /help for commands.\n"
        "  --------------------------------------------\n\n";

    std::vector<Message> history;
    history.push_back({"system", BuildSystemPrompt()});

    for (;;) {
        std::cout << "You: ";
        std::string line;
        if (!std::getline(std::cin, line)) break;
        if (line.empty()) continue;

        if (line == "/exit" || line == "/hide") {
            std::cout << g_name << ": here when you need me.\n";
            break;
        }
        if (line == "/help") {
            std::cout <<
                "  /scan       re-read the body, refresh the report\n"
                "  /brain      what brain I run and why\n"
                "  /name x     rename me (the ritual again)\n"
                "  /persona    cycle tone: butler -> friend -> quiet\n"
                "  /autostart  toggle waking up with the PC\n"
                "  /exit       hide me (I stay in the tray)\n\n";
            continue;
        }
        if (line == "/scan") {
            Dna d = ScanDna();
            std::cout << "  " << DnaLine(d) << "\n"
                      << "  brain: " << g_model << " (ctx " << g_context
                      << ", " << g_threads << " threads)\n"
                      << "  " << g_dna_note << "\n\n";
            continue;
        }
        if (line == "/brain") {
            std::cout << "  model: " << g_model << "\n"
                      << "  context depth: " << g_context
                      << " | threads: " << g_threads << "\n"
                      << "  " << g_dna_note << "\n\n";
            continue;
        }
        if (line.rfind("/name ", 0) == 0) {
            std::string new_name = Trimmed(line.substr(6));
            if (new_name.empty()) {
                std::cout << "  A name cannot be empty.\n\n";
                continue;
            }
            if (new_name.size() > 32) new_name = new_name.substr(0, 32);
            g_name = new_name;
            SaveConfig();
            history[0] = {"system", BuildSystemPrompt()};
            std::cout << "  \"" << g_name << "\". New name accepted. Every trace "
                         "of the old one is gone.\n\n";
            continue;
        }
        if (line == "/persona") {
            if (g_persona == "butler") g_persona = "friend";
            else if (g_persona == "friend") g_persona = "quiet";
            else g_persona = "butler";
            SaveConfig();
            history[0] = {"system", BuildSystemPrompt()};
            std::cout << "  Tone changed: " << g_persona << "\n\n";
            continue;
        }
        if (line == "/autostart") {
            g_autostart_wanted = (g_autostart_wanted == "yes") ? "no" : "yes";
            SaveConfig();
            ApplyAutostart();
            std::cout << "  Wake with PC: " << g_autostart_wanted << "\n\n";
            continue;
        }

        history.push_back({"user", line});

        std::string visible = BrainTurn(history);
        if (visible.empty()) {
            std::cout << g_name << ": one moment - my brain is rejoining.\n\n";
            history.pop_back();
            continue;
        }
        history.push_back({"assistant", visible});
        while (history.size() > kMaxHistoryMessages) {
            history.erase(history.begin() + 1);
        }
        std::cout << g_name << ": " << visible << "\n\n";
    }

    fclose(stdout);
    fclose(stdin);
    FreeConsole();
    g_chat_open = false;
}

DWORD WINAPI ChatThread(LPVOID) {
    RunChat();
    return 0;
}

void OpenChat() {
    bool expected = false;
    if (g_chat_open.compare_exchange_strong(expected, true)) {
        CreateThread(nullptr, 0, ChatThread, nullptr, 0, nullptr);
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_HOTKEY) {
        if (wparam == HOTKEY_CHAT) OpenChat();
        return 0;
    }
    if (msg == WM_TRAY) {
        if (lparam == WM_LBUTTONUP) {
            OpenChat();
        } else if (lparam == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU menu = CreatePopupMenu();
            std::string label = "Talk to " + g_name + " (Ctrl+Alt+J)";
            AppendMenuA(menu, MF_STRING, IDM_OPEN, label.c_str());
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
        if (LOWORD(wparam) == IDM_OPEN) OpenChat();
        if (LOWORD(wparam) == IDM_EXIT) {
            Shell_NotifyIconA(NIM_DELETE, &g_nid);
            PostQuitMessage(0);
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        Shell_NotifyIconA(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    LoadConfig();

    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = "HekaHost";
    RegisterClassA(&wc);
    g_hwnd = CreateWindowExA(0, "HekaHost", "Heka", 0, 0, 0, 0, 0,
                             HWND_MESSAGE, nullptr, instance, nullptr);

    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = LoadIconA(nullptr, MAKEINTRESOURCEA(32512));
    std::string tip = "Heka - " + g_name + " (Ctrl+Alt+J)";
    lstrcpynA(g_nid.szTip, tip.c_str(), (int)sizeof(g_nid.szTip));
    Shell_NotifyIconA(NIM_ADD, &g_nid);

    RegisterHotKey(g_hwnd, HOTKEY_CHAT, MOD_CONTROL | MOD_ALT, 'J');

    g_server_path = LocateServer();
    ChooseBrain();
    ApplyAutostart();
    CreateThread(nullptr, 0, WatchdogThread, nullptr, 0, nullptr);

    if (EnsureBrain()) {
        ShowBalloon(g_first_run
            ? "First contact waiting - Ctrl+Alt+J"
            : "Awake. Ctrl+Alt+J to talk, sir.");
    } else {
        ShowBalloon("Brain could not start - retrying in the background.");
    }

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        if (msg.hwnd == nullptr) continue;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
