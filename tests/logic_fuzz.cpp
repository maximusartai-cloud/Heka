// GENERATED from src/heka.cpp by tests/extract_and_fuzz.py - do not edit.
// Functions are extracted VERBATIM; the stub replaces engine side effects.
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>
#include <random>
#include <algorithm>

static long g_intent_calls = 0;
static std::vector<std::string> g_intents;
static bool ExecuteIntent(const std::string& inner) {
    ++g_intent_calls;
    g_intents.push_back(inner);
    return inner.rfind("hide", 0) == 0;
}


std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string AsciiLower(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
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

std::string ConfigValue(const std::string& raw, const std::string& key) {
    std::istringstream ss(raw);
    std::string line;
    while (std::getline(ss, line)) {
        if (line.rfind(key + "=", 0) == 0) return line.substr(key.size() + 1);
    }
    return "";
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
            break;  // unterminated tag: drop it instead of speaking it aloud
        }
        visible += reply.substr(cursor, begin - cursor);
        std::string inner = reply.substr(begin + open.size(),
                                         close - begin - open.size());
        if (ExecuteIntent(inner)) *hide = true;
        cursor = close + 1;
    }
    return Trimmed(visible);
}

// ============================ test battery ==================================
static long g_checked = 0;
static int g_failures = 0;
#define CHECK(cond) do { ++g_checked; if (!(cond)) { ++g_failures; \
    if (g_failures < 20) std::printf("FAIL %s:%d\n", __FILE__, __LINE__); } } while (0)

int main() {
    std::mt19937 rng(20260101);
    auto rnd_char = [&rng](int lo, int hi) {
        return static_cast<char>(lo + rng() % (hi - lo + 1));
    };
    auto rnd_string = [&](std::size_t n) {
        std::string s;
        for (std::size_t i = 0; i < n; ++i) s += rnd_char(1, 255);
        return s;
    };
    auto rnd_line_safe = [&](std::size_t n) {
        std::string s;
        for (std::size_t i = 0; i < n; ++i) s += rnd_char(0x20, 255);
        return s;
    };

    // ---- 1. Lower / AsciiLower : 2,000,000 random strings
    for (int i = 0; i < 1000000; ++i) {
        std::string s = rnd_string(rng() % 64);
        std::string a = Lower(s), b = AsciiLower(s);
        CHECK(a.size() == s.size() && b.size() == s.size());
        bool ok = true;
        for (std::size_t k = 0; k < s.size(); ++k) {
            if (static_cast<char>(std::tolower(static_cast<unsigned char>(s[k]))) != a[k]) ok = false;
            char lo = (s[k] >= 'A' && s[k] <= 'Z')
                          ? static_cast<char>(s[k] - 'A' + 'a') : s[k];
            if (b[k] != lo) ok = false;
        }
        if (!ok) {
            std::printf("LOWERCASE BAD: bytes=");
            for (unsigned char c : s) std::printf("%02X ", c);
            std::printf("\n got_a=");
            for (unsigned char c : a) std::printf("%02X ", c);
            std::printf("\n got_b=");
            for (unsigned char c : b) std::printf("%02X ", c);
            std::printf("\n");
            return 3;
        }
        CHECK(ok);
    }

    // ---- 2. Trimmed : 2,000,000 random strings, idempotence + bounds
    const std::string trim_set = " \n\r\t.,!?\"*#";
    for (int i = 0; i < 2000000; ++i) {
        std::string s = rnd_string(rng() % 40);
        std::string t = Trimmed(s);
        CHECK(t.empty() || t.find_first_not_of(trim_set) == 0);
        CHECK(t.empty() || t.find_last_not_of(trim_set) == t.size() - 1);
        CHECK(Trimmed(t) == t);
    }

    // ---- 3. ConfigValue : 1,000,000 random ini bodies
    for (int i = 0; i < 1000000; ++i) {
        std::string ini;
        int lines_n = 1 + rng() % 8;
        std::string want_key = "k" + std::to_string(rng() % lines_n);
        std::string want_val = rnd_line_safe(rng() % 12);
        for (int k = 0; k < lines_n; ++k) {
            std::string key = "k" + std::to_string(k);
            ini += key + "=" + (k == std::stoi(want_key.substr(1)) ? want_val : rnd_line_safe(rng() % 8)) + "\n";
        }
        CHECK(ConfigValue(ini, want_key) == want_val);
        CHECK(ConfigValue(ini, "missing").empty());
    }

    // ---- 4. EscapeJson : 2,000,000 random strings + exhaustive bytes
    auto json_ok = [](const std::string& out, const std::string& in) {
        // round-trip through a naive JSON string scanner
        std::string back;
        for (std::size_t i = 0; i < out.size(); ++i) {
            if (out[i] == '\\') {
                if (i + 1 >= out.size()) return false;
                char n = out[++i];
                switch (n) {
                    case '"': back += '"'; break;
                    case '\\': back += '\\'; break;
                    case 'n': back += '\n'; break;
                    case 'r': back += '\r'; break;
                    case 't': back += '\t'; break;
                    case 'u': {
                        if (i + 4 >= out.size()) return false;
                        std::string hex = out.substr(i + 1, 4);
                        int v = std::strtol(hex.c_str(), nullptr, 16);
                        back += static_cast<char>(v);
                        i += 4;
                        break;
                    }
                    default: return false;
                }
            } else back += out[i];
        }
        return back == in && out.find('\n') == std::string::npos;
    };
    for (int i = 0; i < 2000000; ++i) {
        std::string s = rnd_string(rng() % 48);
        std::string e = EscapeJson(s);
        CHECK(json_ok(e, s));
    }
    for (int b = 1; b < 256; ++b) {
        std::string s(3, static_cast<char>(b));
        std::string e = EscapeJson(s);
        CHECK(json_ok(e, s));
        ++g_checked;
    }

    // ---- 5. VoiceLangFor : exhaustive 2-byte matrix (x4 positions) + 3M random
    const char* expect_lead[256] = {nullptr};
    auto set = [&expect_lead](unsigned char lead, const char* lang) {
        expect_lead[lead] = lang;
    };
    set(0xD8,"ar"); set(0xD9,"ar"); set(0xD7,"he");
    set(0xCE,"el"); set(0xCF,"el"); set(0xD0,"ru"); set(0xD1,"ru");
    for (unsigned lead = 0; lead < 256; ++lead) {
        for (unsigned cont = 0x80; cont < 0xC0; ++cont) {
            std::string s;
            s += static_cast<char>(lead);
            s += static_cast<char>(cont);
            s += "ab";
            std::string got = VoiceLangFor(s);
            ++g_checked;
            const char* want = expect_lead[lead];
            if (lead == 0xE0) {
                if (cont >= 0xA0 && cont <= 0xA5) want = "hi";
                else if (cont == 0xA6 || cont == 0xA7) want = "bn";
                else if (cont == 0xAE || cont == 0xAF) want = "ta";
                else if (cont == 0xB8 || cont == 0xB9) want = "th";
                else want = nullptr;
            } else if (lead == 0xE3) {
                want = (cont >= 0x80 && cont <= 0x83) ? "ja" : nullptr;
            } else if (lead >= 0xE4 && lead <= 0xEA) {
                want = "zh";
            } else if (lead == 0xED) {
                want = (cont >= 0x80 && cont <= 0x9F) ? "ko" : nullptr;
            } else if (lead == 0xEE || lead == 0xEF) {
                want = "ko";
            }
            if (want) CHECK(got == want);
            else CHECK(got == "en" || got == std::string(want ? want : ""));
        }
    }
    const char* scripts[] = {"\xD8\xA7", "\xD0\xB0", "\xCE\xB1",
                             "\xE3\x81\x82", "\xE4\xB8\x80",
                             "\xED\x95\x9C", "\xE0\xA4\x85",
                             "\xE0\xB8\x99", "abcdef"};
    for (int i = 0; i < 3000000; ++i) {
        std::string s;
        int n = 1 + rng() % 12;
        for (int k = 0; k < n; ++k) s += scripts[rng() % 9];
        if (rng() % 2) s += rnd_string(rng() % 6);
        std::string got = VoiceLangFor(s);
        if (got != "ar" && got != "ru" && got != "el" && got != "ja" &&
            got != "zh" && got != "ko" && got != "hi" && got != "th" &&
            got != "he" && got != "bn" && got != "ta" && got != "en") {
            std::printf("BAD input len=%zu got=%s bytes=", s.size(), got.c_str());
            for (unsigned char c : s) std::printf("%02X ", c);
            std::printf("\n");
            return 2;
        }
        ++g_checked;
    }

    // ---- 6. yes/no/persona : exhaustive keyword corpus + 500K noisy variants
    const char* yes_words[] = {"yes","yeah","yep","okay","ok","sure","do it",
                               "please","aywa","aiwa","tamam"};
    for (const char* w : yes_words) {
        CHECK(SaidYes(std::string(" ") + w));
        ++g_checked;
    }
    const char* no_words[] = {"no","not","never","nope","la","lama","khalas"};
    for (const char* w : no_words) {
        CHECK(SaidNo(std::string(" ") + w));
        ++g_checked;
    }
    CHECK(!SaidYes("no")); ++g_checked;
    CHECK(!SaidNo("yes")); ++g_checked;
    for (int i = 0; i < 500000; ++i) {
        std::string s;
        int n = 1 + rng() % 6;
        for (int k = 0; k < n; ++k) {
            std::string w = (rng() % 2) ? yes_words[rng() % 11]
                                        : no_words[rng() % 7];
            s += w + " ";
        }
        bool y = SaidYes(s), nn = SaidNo(s);
        CHECK(y || nn);
        std::string p = PersonaFromSpeech(s + " butler friend quiet");
        CHECK(p == "butler" || p == "friend" || p == "quiet");
    }

    // ---- 7a. StripAndExecute : 2,000,000 well-formed replies
    auto rnd_text = [&](std::size_t n) {
        std::string s;
        for (std::size_t i = 0; i < n; ++i) s += rnd_char('a', 'z');
        return s;
    };
    for (int i = 0; i < 2000000; ++i) {
        std::string reply = rnd_text(rng() % 10);
        int tags = rng() % 4;
        for (int k = 0; k < tags; ++k) {
            reply += " [ACTION:" + std::string(rng() % 2 ? "rename" : "scan")
                   + ":" + rnd_text(rng() % 6) + "]";
            reply += rnd_text(rng() % 8);
        }
        bool want_hide = (rng() % 3 == 0);
        if (want_hide) reply += " [ACTION:hide]";
        g_intents.clear();
        bool hide = false;
        std::string visible = StripAndExecute(reply, &hide);
        CHECK(g_intents.size() == std::string::size_type(tags + (want_hide ? 1 : 0)));
        CHECK(visible.find("[ACTION:") == std::string::npos);
        if (want_hide) CHECK(hide);
    }

    // ---- 7b. malformed tags must never leak into the spoken text
    for (int i = 0; i < 1000000; ++i) {
        std::string reply = rnd_text(rng() % 10);
        switch (rng() % 4) {
            case 0: reply += " [ACTION:rename"; break;           // no close
            case 1: reply += " [ACTION"; break;                  // not a tag
            case 2: reply += " []] [ACTION:scan:x]]"; break;     // bracket soup
            case 3: reply += " [ACTION:" + rnd_text(3); break;   // garbage value
        }
        g_intents.clear();
        bool hide = false;
        std::string visible = StripAndExecute(reply, &hide);
        CHECK(visible.find("[ACTION:") == std::string::npos);
    }

    std::printf("TOTAL CHECKS: %ld\n", g_checked);
    std::printf("INTENT CALLS : %ld\n", g_intent_calls);
    std::printf("FAILURES     : %d\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
