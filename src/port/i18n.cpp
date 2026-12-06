/* i18n.cpp -- OpenCol's own text in the player's language (i18n.h, docs/text.md): the gettext
 * catalogues read, a language's plural rule evaluated, its words written in the game's
 * characters, OPENCOL.TXT's keys replaced. */
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include "dos_files.h"
#include "i18n.h"

/* the files built in (CMakeLists.txt: src/port/text/, made into a source of the build) */
struct EmbeddedFile {
    const char *name;
    const unsigned char *data;
    unsigned size;
};
extern "C" const EmbeddedFile opencol_files[];
extern "C" const int opencol_files_count;

static bool built_in(const char *name, std::string &out)
{
    for (int i = 0; i < opencol_files_count; i++)
        if (!strcmp(opencol_files[i].name, name)) {
            out.assign((const char *)opencol_files[i].data, opencol_files[i].size);
            return true;
        }
    return false;
}

/* a file the player put beside the game's or in OpenCol's folder, else the built-in one */
static bool text_file(const char *name, std::string &out)
{
    std::vector<uint8_t> bytes;
    if (dos_read_whole(name, bytes)) {
        out.assign(bytes.begin(), bytes.end());
        return true;
    }
    return built_in(name, out);
}

/* ---------------------------------------------------------------- a catalogue (.po, .pot) */

struct Message {
    std::string id, plural;
    std::vector<std::string> forms; /* msgstr, or msgstr[0..] */
    bool fuzzy = false;
};

struct Catalogue {
    std::map<std::string, Message> by_key; /* msgctxt: the key */
    std::string plural_rule = "n != 1";
    int nplurals = 2;
};

static std::string unquote(const char *p)
{
    std::string s;
    while (*p && *p != '"')
        p++;
    if (*p != '"')
        return s;
    for (p++; *p && *p != '"'; p++) {
        if (*p != '\\' || !p[1]) {
            s += *p;
            continue;
        }
        p++;
        s += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p; /* \" \\ */
    }
    return s;
}

/* the header's "Plural-Forms: nplurals=N; plural=EXPR;" */
static void plural_forms(Catalogue &c, const std::string &header)
{
    size_t at = header.find("Plural-Forms:");
    if (at == std::string::npos)
        return;
    std::string line = header.substr(at, header.find('\n', at) - at);
    size_t n = line.find("nplurals="), e = line.find("plural=", n == std::string::npos ? 0 : n + 9);
    if (n != std::string::npos)
        c.nplurals = atoi(line.c_str() + n + 9);
    if (e != std::string::npos) {
        std::string rule = line.substr(e + 7);
        size_t semi = rule.rfind(';');
        c.plural_rule = semi == std::string::npos ? rule : rule.substr(0, semi);
    }
}

static Catalogue parse(const std::string &text)
{
    Catalogue c;
    Message m;
    std::string key, *field = nullptr;
    bool has_key = false;
    auto done = [&]() {
        if (has_key)
            c.by_key[key] = m;
        else if (m.id.empty() && !m.forms.empty())
            plural_forms(c, m.forms[0]); /* the header */
        m = Message();
        key.clear();
        has_key = false;
        field = nullptr;
    };
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const char *l = line.c_str();
        while (*l == ' ' || *l == '\t')
            l++;
        if (!*l) {
            done();
            continue;
        }
        if (l[0] == '#') {
            if (l[1] == ',' && strstr(l, "fuzzy"))
                m.fuzzy = true;
            continue;
        }
        if (!strncmp(l, "msgctxt", 7)) {
            if (has_key || !m.id.empty() || !m.forms.empty())
                done(); /* (an entry without a blank line before it) */
            key = unquote(l + 7);
            has_key = true;
            field = &key;
        } else if (!strncmp(l, "msgid_plural", 12)) {
            m.plural = unquote(l + 12);
            field = &m.plural;
        } else if (!strncmp(l, "msgid", 5)) {
            m.id = unquote(l + 5);
            field = &m.id;
        } else if (!strncmp(l, "msgstr", 6)) {
            size_t i = l[6] == '[' ? (size_t)atoi(l + 7) : 0;
            if (m.forms.size() <= i)
                m.forms.resize(i + 1);
            m.forms[i] = unquote(strchr(l, ' ') ? strchr(l, ' ') : l + 6);
            field = &m.forms[i];
        } else if (l[0] == '"' && field)
            *field += unquote(l);
    }
    done();
    return c;
}

/* ---------------------------------------------------------------- the plural rule
 *
 * A C expression of n (gettext's): ?: || && == != < > <= >= + - * / % ! and parentheses. */

struct Rule {
    const char *p;
    long n;
    bool bad = false;

    void space()
    {
        while (*p == ' ' || *p == '\t')
            p++;
    }
    bool eat(const char *op)
    {
        space();
        size_t k = strlen(op);
        if (strncmp(p, op, k))
            return false;
        if (k == 1 && (*op == '<' || *op == '>' || *op == '!' || *op == '=') && p[1] == '=')
            return false; /* (<= is not <) */
        if (k == 1 && (*op == '&' || *op == '|'))
            return false;
        p += k;
        return true;
    }
    long primary()
    {
        space();
        if (eat("(")) {
            long v = ternary();
            if (!eat(")"))
                bad = true;
            return v;
        }
        if (eat("!"))
            return !primary();
        if (*p == 'n') {
            p++;
            return n;
        }
        if (isdigit((unsigned char)*p))
            return strtol(p, (char **)&p, 10);
        bad = true;
        return 0;
    }
    long mul()
    {
        long v = primary();
        for (;;) {
            if (eat("*"))
                v *= primary();
            else if (eat("/")) {
                long d = primary();
                v = d ? v / d : 0;
            } else if (eat("%")) {
                long d = primary();
                v = d ? v % d : 0;
            } else
                return v;
        }
    }
    long add()
    {
        long v = mul();
        for (;;) {
            if (eat("+"))
                v += mul();
            else if (eat("-"))
                v -= mul();
            else
                return v;
        }
    }
    long rel()
    {
        long v = add();
        for (;;) {
            if (eat("<="))
                v = v <= add();
            else if (eat(">="))
                v = v >= add();
            else if (eat("<"))
                v = v < add();
            else if (eat(">"))
                v = v > add();
            else
                return v;
        }
    }
    long eq()
    {
        long v = rel();
        for (;;) {
            if (eat("=="))
                v = v == rel();
            else if (eat("!="))
                v = v != rel();
            else
                return v;
        }
    }
    long conj()
    {
        long v = eq();
        while (eat("&&")) {
            long w = eq();
            v = v && w;
        }
        return v;
    }
    long disj()
    {
        long v = conj();
        while (eat("||")) {
            long w = conj();
            v = v || w;
        }
        return v;
    }
    long ternary()
    {
        long c = disj();
        if (!eat("?"))
            return c;
        long a = ternary();
        if (!eat(":"))
            bad = true;
        long b = ternary();
        return c ? a : b;
    }
};

static int plural_index(const Catalogue &c, long n)
{
    Rule r{c.plural_rule.c_str(), n};
    long v = r.ternary();
    r.space();
    if (r.bad || *r.p)
        v = n != 1; /* (a rule this reader cannot read: English's) */
    return v < 0 || v >= c.nplurals ? 0 : (int)v;
}

/* ---------------------------------------------------------------- the game's characters
 *
 * The game's fonts have 128 glyphs: 7-bit ASCII. A letter past it is written without its accent
 * (Latin-1 and Latin Extended-A), anything else as "?". */

static const char *ascii_of(uint32_t cp)
{
    static const char *latin1[96] = {
        " ", "!",  "c", "L", "?", "Y", "|",  "S", "\"", "(c)", "a", "<<", "-",   "-",   "(r)", "-",  /* A0 */
        "o", "+-", "2", "3", "'", "u", "P",  ".", ",",  "1",   "o", ">>", "1/4", "1/2", "3/4", "?",  /* B0 */
        "A", "A",  "A", "A", "A", "A", "AE", "C", "E",  "E",   "E", "E",  "I",   "I",   "I",   "I",  /* C0 */
        "D", "N",  "O", "O", "O", "O", "O",  "x", "O",  "U",   "U", "U",  "U",   "Y",   "Th",  "ss", /* D0 */
        "a", "a",  "a", "a", "a", "a", "ae", "c", "e",  "e",   "e", "e",  "i",   "i",   "i",   "i",  /* E0 */
        "d", "n",  "o", "o", "o", "o", "o",  "/", "o",  "u",   "u", "u",  "u",   "y",   "th",  "y"}; /* F0 */
    static const char extended_a[] = /* U+0100..U+017F, the letter without its mark */
        "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIi??JjKkkLlLlLlLlLlNnNnNnnNnOoOoOo??"
        "RrRrRrSsSsSsSsTtTtT"
        "tUuUuUuUuUuUuWwYyYZzZzZzs";
    static char one[2];
    if (cp >= 0xa0 && cp <= 0xff)
        return latin1[cp - 0xa0];
    switch (cp) {
    case 0x132:
        return "IJ";
    case 0x133:
        return "ij";
    case 0x152:
        return "OE";
    case 0x153:
        return "oe";
    case 0x2018:
    case 0x2019:
        return "'";
    case 0x201c:
    case 0x201d:
        return "\"";
    case 0x2013:
    case 0x2014:
        return "-";
    case 0x2026:
        return "...";
    }
    if (cp >= 0x100 && cp < 0x100 + sizeof extended_a - 1) {
        one[0] = extended_a[cp - 0x100];
        return one;
    }
    return "?";
}

static std::string game_chars(const std::string &utf8)
{
    std::string out;
    const unsigned char *s = (const unsigned char *)utf8.c_str();
    while (*s) {
        uint32_t cp = *s;
        int more = cp < 0x80      ? 0
            : (cp & 0xe0) == 0xc0 ? 1
            : (cp & 0xf0) == 0xe0 ? 2
            : (cp & 0xf8) == 0xf0 ? 3
                                  : -1;
        if (more < 0) {
            out += '?';
            s++;
            continue;
        }
        cp = more ? cp & (0x3f >> more) : cp;
        s++;
        for (int k = 0; k < more && (*s & 0xc0) == 0x80; k++, s++)
            cp = cp << 6 | (*s & 0x3f);
        if (cp < 0x80)
            out += (char)cp;
        else
            out += ascii_of(cp);
    }
    return out;
}

/* ---------------------------------------------------------------- the language */

static Catalogue s_english, s_lang;
static std::string s_code = "en", s_wanted = "en"; /* the language in use, and the one asked for */
static bool s_loaded, s_pending;
static std::map<std::string, std::string> s_cache; /* key (and form): the text in the game's characters */

/* the catalogues, read at the first word asked for: OPENCOL.INI names the language before the
 * game's folders are known (dos.h), and a translator's LANG.po is found in them */
static void load(void)
{
    if (!s_loaded) {
        s_loaded = true;
        std::string pot;
        if (built_in("opencol.pot", pot))
            s_english = parse(pot);
    }
    if (!s_pending)
        return;
    s_pending = false;
    s_cache.clear();
    s_lang = Catalogue();
    s_code = "en";
    if (s_wanted.empty() || s_wanted == "en")
        return;
    std::string po;
    if (!text_file((s_wanted + ".po").c_str(), po)) {
        fprintf(stderr, "opencol: no text in the language %s: English\n", s_wanted.c_str());
        return;
    }
    s_lang = parse(po);
    s_code = s_wanted;
}

extern "C" int i18n_set_language(const char *code)
{
    s_wanted = code ? code : "";
    s_pending = true;
    s_cache.clear();
    load();
    return s_code == s_wanted || (s_wanted.empty() && s_code == "en");
}

extern "C" void i18n_folders_set(void)
{
    s_pending = true;
}

extern "C" const char *i18n_language(void)
{
    load();
    return s_code.c_str();
}

/* the key's text before it is formatted (UTF-8): the language's, else English's; the key itself */
static std::string text_of(const char *key, bool plural, long n)
{
    auto t = s_lang.by_key.find(key);
    if (t != s_lang.by_key.end() && !t->second.fuzzy) {
        size_t form = plural ? (size_t)plural_index(s_lang, n) : 0;
        if (form < t->second.forms.size() && !t->second.forms[form].empty())
            return t->second.forms[form];
    }
    auto e = s_english.by_key.find(key);
    if (e != s_english.by_key.end())
        return plural && n != 1 && !e->second.plural.empty() ? e->second.plural : e->second.id;
    return key;
}

static const char *cached(const char *key, bool plural, long n)
{
    load();
    std::string k = plural
        ? std::string(key) + '\x01' + std::to_string(plural_index(s_lang, n)) + (n != 1 ? "p" : "s")
        : std::string(key);
    auto it = s_cache.find(k);
    if (it == s_cache.end())
        it = s_cache.emplace(k, game_chars(text_of(key, plural, n))).first;
    return it->second.c_str();
}

extern "C" const char *tr(const char *key)
{
    return cached(key, false, 0);
}

extern "C" const char *tr_n(const char *key, long n)
{
    return cached(key, true, n);
}

/* ---------------------------------------------------------------- formatting */

enum ArgType { ARG_NONE, ARG_INT, ARG_LONG, ARG_STR };

struct Conversion {
    int index;     /* the argument, from 0 */
    char spec[16]; /* the printf conversion without its position: "%-3d" */
    ArgType type;
};

/* the format's conversions, each with its argument; false when it mixes positions and order */
static bool conversions(const char *f, std::vector<Conversion> &out)
{
    int next = 0;
    bool positional = false, ordered = false;
    for (const char *p = f; *p; p++) {
        if (*p != '%')
            continue;
        if (p[1] == '%') {
            p++;
            continue;
        }
        Conversion c{};
        const char *q = p + 1;
        int pos = 0;
        while (isdigit((unsigned char)*q))
            pos = pos * 10 + (*q++ - '0');
        if (*q == '$' && pos > 0) {
            c.index = pos - 1;
            positional = true;
            q++;
        } else {
            q = p + 1;
            c.index = next++;
            ordered = true;
        }
        std::string spec = "%";
        while (*q && strchr("-+ #0123456789.", *q))
            spec += *q++;
        bool l = *q == 'l';
        if (l)
            spec += *q++;
        if (!*q)
            return false;
        spec += *q;
        c.type = strchr("diuxXc", *q) ? (l ? ARG_LONG : ARG_INT) : *q == 's' ? ARG_STR : ARG_NONE;
        if (c.type == ARG_NONE || spec.size() >= sizeof c.spec)
            return false;
        snprintf(c.spec, sizeof c.spec, "%s", spec.c_str());
        out.push_back(c);
        p = q;
    }
    return !(positional && ordered);
}

static int format(char *out, size_t size, const char *f, va_list ap)
{
    std::vector<Conversion> cs;
    if (!conversions(f, cs)) {
        int n = snprintf(out, size, "%s", f); /* (a format this cannot read: its words as they are) */
        return n < 0 ? 0 : n;
    }
    int count = 0;
    for (const Conversion &c : cs)
        count = c.index + 1 > count ? c.index + 1 : count;
    std::vector<ArgType> types((size_t)count, ARG_INT);
    for (const Conversion &c : cs)
        types[(size_t)c.index] = c.type;
    struct Arg {
        long i;
        const char *s;
    };
    std::vector<Arg> args((size_t)count);
    for (int k = 0; k < count; k++) /* in their order: each read as its conversion says */
        if (types[(size_t)k] == ARG_STR)
            args[(size_t)k].s = va_arg(ap, const char *);
        else if (types[(size_t)k] == ARG_LONG)
            args[(size_t)k].i = va_arg(ap, long);
        else
            args[(size_t)k].i = va_arg(ap, int);
    std::string s;
    size_t k = 0;
    char piece[256];
    for (const char *p = f; *p; p++) {
        if (*p != '%') {
            s += *p;
            continue;
        }
        if (p[1] == '%') {
            s += '%';
            p++;
            continue;
        }
        const Conversion &c = cs[k++];
        const Arg &a = args[(size_t)c.index];
        if (c.type == ARG_STR)
            snprintf(piece, sizeof piece, c.spec, a.s ? a.s : "");
        else if (c.type == ARG_LONG)
            snprintf(piece, sizeof piece, c.spec, a.i);
        else
            snprintf(piece, sizeof piece, c.spec, (int)a.i);
        s += piece;
        while (*p && !strchr("diuxXcs", *p)) /* (to the conversion's letter) */
            p++;
    }
    int n = snprintf(out, size, "%s", s.c_str());
    return n < 0 ? 0 : n;
}

extern "C" int trf(char *out, size_t size, const char *key, ...)
{
    va_list ap;
    va_start(ap, key);
    int n = format(out, size, tr(key), ap);
    va_end(ap);
    return n;
}

extern "C" int trf_n(char *out, size_t size, const char *key, long count, ...)
{
    va_list ap;
    va_start(ap, count);
    int n = format(out, size, tr_n(key, count), ap);
    va_end(ap);
    return n;
}

/* the tests' (tests/rules/test_text.py): trf with up to four ints, called from C (Python's ctypes
 * cannot pass a variadic call's arguments as Apple's arm64 ABI wants them) */
extern "C" int port_trf_ints(char *out, size_t size, const char *key, int a, int b, int c, int d)
{
    return trf(out, size, key, a, b, c, d);
}

/* ---------------------------------------------------------------- OPENCOL.TXT */

void i18n_opencol_txt(std::vector<uint8_t> &out)
{
    std::string text, done;
    if (!built_in("OPENCOL.TXT", text)) /* (the layout is OpenCol's: no copy of the player's) */
        return;
    for (size_t at = 0;;) {
        size_t open = text.find("<<", at), close = open == std::string::npos ? open : text.find(">>", open);
        if (close == std::string::npos) {
            done += text.substr(at);
            break;
        }
        done += text.substr(at, open - at);
        done += tr(text.substr(open + 2, close - open - 2).c_str());
        at = close + 2;
    }
    out.assign(done.begin(), done.end());
}
