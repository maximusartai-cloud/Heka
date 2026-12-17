#!/usr/bin/env python3
"""Regenerate tests/logic_fuzz.cpp: extracts the pure decision-logic
functions verbatim from src/heka.cpp and prepends them to the test
battery. Run this after changing any of the extracted functions."""
import re

SRC = 'src/heka.cpp'
OUT = 'tests/logic_fuzz.cpp'
MARKER = '// ============================ test battery'

lines = open(SRC).read().split('\n')


def extract(sig_re):
    for i, ln in enumerate(lines):
        if re.search(sig_re, ln):
            buf = [ln]
            depth = ln.count('{') - ln.count('}')
            j = i
            while depth > 0:
                j += 1
                buf.append(lines[j])
                depth += lines[j].count('{') - lines[j].count('}')
            return '\n'.join(buf)
    raise SystemExit('function not found: ' + sig_re)


WANTED = [
    ('Lower',             r'^std::string Lower\(std::string s\) \{'),
    ('AsciiLower',        r'^std::string AsciiLower\(std::string s\) \{'),
    ('Trimmed',           r'^std::string Trimmed\(const std::string& s\) \{'),
    ('ConfigValue',       r'^std::string ConfigValue\(const std::string& raw, const std::string& key\) \{'),
    ('EscapeJson',        r'^std::string EscapeJson\(const std::string& text\) \{'),
    ('VoiceLangFor',      r'^std::string VoiceLangFor\(const std::string& s\) \{'),
    ('SaidYes',           r'^bool SaidYes\(const std::string& text\) \{'),
    ('SaidNo',            r'^bool SaidNo\(const std::string& text\) \{'),
    ('PersonaFromSpeech', r'^std::string PersonaFromSpeech\(const std::string& text\) \{'),
    ('StripAndExecute',   r'^std::string StripAndExecute\(const std::string& reply, bool\* hide\) \{'),
]

STUBS = r'''#include <cctype>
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
'''

harness = open(OUT).read()
_, _, battery = harness.partition(MARKER)
if not battery:
    raise SystemExit('test battery marker missing from ' + OUT)

parts = [extract(sig) for _, sig in WANTED]
head = ('// GENERATED from src/heka.cpp by tests/extract_and_fuzz.py - do not edit.\n'
        '// Functions are extracted VERBATIM; the stub replaces engine side effects.\n'
        + STUBS + '\n\n' + '\n\n'.join(parts) + '\n\n')
open(OUT, 'w').write(head + MARKER + battery)
print('regenerated', OUT, 'with', len(parts), 'verbatim functions')
