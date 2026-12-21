/* rules.cpp -- the rule options' table, the game's and the chosen values, and their record in a
 * saved game (rules.h). */
#define MSC_IMPL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "rules.h"
#include "game_limits.h"
#include "debug_env.h"
#include "log.h"

/* A new option is a new line, with the next number (never one used before, even by an option
 * since removed) and its enum Rule beside it in rules.h. Its default (the 4th field) is decided
 * in its issue, with the community; until then it is 0, the original's rule. */
static const RuleInfo k_rules[] = {
    {RULE_CUSTOM_HOUSE_OBEYS_BOYCOTTS, "custom-house-obeys-boycotts", 2, 1, RULE_CHOICE,
     "A human's Custom House keeps a good Parliament boycotts in store and sells it again when the "
     "boycott ends (the arrears paid, or Jakob Fugger). After the Declaration it sells everything."},
    {RULE_AI_LOADS_WHAT_IT_PLANS, "ai-loads-what-it-plans", 2, 0, RULE_SIMULATION,
     "A computer player's ship or wagon train loading goods in its colony takes what it planned: it "
     "leaves the colony its horses up to 25 short of the warehouse's limit, 100 tools and muskets, "
     "and 10 food below 110. The original takes up to 100 whatever it planned."},
    {RULE_COLONISTS_MAY_LEAVE_STOCKADES, "colonists-may-leave-stockades", 2, 0, RULE_CHOICE,
     "Colonists may leave a colony with a stockade, fort or fortress as they leave any other, and "
     "the last one abandons it, as in FreeCol's own rules. The original keeps 3 colonists behind "
     "walls, so a fortified colony can never be abandoned."},
    {RULE_PASSENGERS_STAY_ABOARD, "passengers-stay-aboard", 2, 0, RULE_SIMULATION,
     "Each colonist, soldier or treasure at sea sails on a ship of its own: a ship leaving takes its "
     "own passengers, then those boarding in port, never another ship's on the same square, nor in "
     "Europe's arrivals. The original's first ship to leave takes whoever fits."},
    {RULE_HAMMERS_AND_BELLS_CARRY_OVER, "hammers-and-bells-carry-over", 2, 1, RULE_SIMULATION,
     "The hammers a colony makes past what its build costs go to the next build, and the bells "
     "past a Founding Father's go to the next father: those of the turn that finished it. The "
     "original throws them away."},
    {RULE_PIONEERS_PLANT_FOREST, "pioneers-plant-forest", 2, 0, RULE_SIMULATION,
     "A pioneer may plant forest on open land that is not plowed (Orders > Plant Forest, N): it "
     "takes as long as clearing that forest and 20 tools, and a road stays. The original never "
     "lets a cleared forest grow back."},
    {RULE_RAISED_LIMITS, "raised-limits", 2, 1, RULE_SIMULATION,
     "The game holds up to 2,000 units (1,000 a nation) and 100 colonies (50 a nation). The original "
     "stops at 300 units (200 a nation) and 48 colonies (38 a nation), its DOS memory's limits."},
    {RULE_COLONIES_AFTER_INDEPENDENCE, "colonies-after-independence", 2, 1, RULE_SIMULATION,
     "Once the War of Independence is won, new colonies may be founded and colonists may join "
     "colonies again. The original refuses both from the Declaration to the end of the game, "
     "saying no colonies can be founded during the war, even after it is over."},
    {RULE_EUROPE_AFTER_INDEPENDENCE, "europe-after-independence", 2, 1, RULE_SIMULATION,
     "Once the War of Independence is won, ships may sail to Europe and back again. The original "
     "refuses it from the Declaration to the end of the game, saying ships cannot sail to Europe "
     "for the duration of the war, even after it is over."},
    {RULE_TRADEROUTE_UNLOAD_CAP, "traderoute-unload-cap", 2, 0, RULE_SIMULATION,
     "A trade route unloads at a colony only what its warehouse holds (food has no limit); the rest "
     "stays aboard for the next stop. The original unloads it all, and what is past the warehouse "
     "spoils."},
};
enum { N_RULES = sizeof k_rules / sizeof k_rules[0] };
/* each option's value, by its place in the table; 0 is the original's (zeroed as a static) */
static int16_t s_game[N_RULES], s_chosen[N_RULES];

static int slot(int number)
{
    for (int k = 0; k < N_RULES; k++)
        if (k_rules[k].id == number)
            return k;
    return -1;
}

static bool valid(int k, int value)
{
    return value >= 0 && value < k_rules[k].values;
}

int rule(Rule r)
{
    int k = slot(r);
    return k >= 0 ? s_game[k] : 0;
}

const RuleInfo *rule_info(int k)
{
    return k >= 0 && k < N_RULES ? &k_rules[k] : nullptr;
}

/* the option's place in the table by its name, or -1 */
static int named(const char *name)
{
    for (int k = 0; k < N_RULES; k++)
        if (!strcmp(k_rules[k].name, name))
            return k;
    return -1;
}

const RuleInfo *rule_named(const char *name)
{
    int k = named(name);
    return k >= 0 ? &k_rules[k] : nullptr;
}

static std::string text_of(const int16_t *set)
{
    std::string t;
    for (int k = 0; k < N_RULES; k++)
        if (set[k])
            t += (t.empty() ? "" : ",") + std::string(k_rules[k].name) + ":" + std::to_string(set[k]);
    return t;
}

const char *rules_text(void)
{
    static std::string t;
    t = text_of(s_game);
    return t.c_str();
}

int rules_choose(const char *text)
{
    int refused = 0;
    memset(s_chosen, 0, sizeof s_chosen);
    for (const char *p = text; *p;) {
        const char *end = strchr(p, ',');
        std::string item(p, end ? (size_t)(end - p) : strlen(p));
        p = end ? end + 1 : p + strlen(p);
        while (!item.empty() && (item.back() == ' ' || item.back() == '\t'))
            item.pop_back();
        while (!item.empty() && (item[0] == ' ' || item[0] == '\t'))
            item.erase(0, 1);
        if (item.empty())
            continue;
        size_t colon = item.find(':');
        std::string name = item.substr(0, colon);
        char *num_end = nullptr;
        long value = colon == std::string::npos ? 1 : strtol(item.c_str() + colon + 1, &num_end, 10);
        int k = named(name.c_str());
        if (k < 0 || (num_end && (num_end == item.c_str() + colon + 1 || *num_end))
            || !valid(k, (int)value)) {
            log_msg(LOG_WARN, "OPENCOL.INI's [Rules]: %s is not a rule option of this OpenCol%s",
                    item.c_str(), k >= 0 ? " at that value" : "");
            refused++;
            continue;
        }
        s_chosen[k] = (int16_t)value;
    }
    return refused;
}

/* the game's rules in the log: what it plays by, from its start or its load */
static void log_rules(const char *when)
{
    std::string t = text_of(s_game);
    log_msg(LOG_PORT, "rules (%s): %s", when, t.empty() ? "the original's" : t.c_str());
}

void rules_new_game(void)
{
    if (debug_env(ENV_OPENCOL_RECORD)) { /* the original replays the session: its rules */
        memset(s_game, 0, sizeof s_game);
        if (!text_of(s_chosen).empty())
            log_msg(LOG_WARN, "a recorded session plays by the original's rules, not OPENCOL.INI's");
    } else
        memcpy(s_game, s_chosen, sizeof s_game);
    limits_follow_rules();
    log_rules("a new game");
}

/* ---- in a saved game */

static uint16_t u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

/* an entry's bytes: number, value, flags, the name's length and the name */
enum { ENTRY_HEAD = 7 };

static uint32_t entry_size(int k)
{
    return ENTRY_HEAD + (uint32_t)strlen(k_rules[k].name);
}

uint32_t rules_record(uint8_t *out, uint32_t size)
{
    uint16_t n = 0;
    uint32_t len = 2;
    for (int k = 0; k < N_RULES; k++)
        if (s_game[k])
            n++, len += entry_size(k);
    if (!n || len > size)
        return 0;
    put16(out, n);
    uint8_t *e = out + 2;
    for (int k = 0; k < N_RULES; k++)
        if (s_game[k]) {
            uint8_t name = (uint8_t)strlen(k_rules[k].name);
            put16(e, (uint16_t)k_rules[k].id);
            put16(e + 2, (uint16_t)s_game[k]);
            put16(e + 4, k_rules[k].kind == RULE_SIMULATION ? RULE_REQUIRED : 0);
            e[6] = name;
            memcpy(e + ENTRY_HEAD, k_rules[k].name, name);
            e += ENTRY_HEAD + name;
        }
    return len;
}

/* a record's entries, read */
struct Entry {
    uint16_t number;
    int16_t value;
    uint16_t flags;
    std::string name;
};

/* the record's entries into out; false when it is not a record */
static bool entries(const uint8_t *record, uint32_t len, std::vector<Entry> &out)
{
    out.clear();
    if (len < 2)
        return false;
    uint32_t at = 2;
    for (uint16_t i = 0, n = u16(record); i < n; i++) {
        if (len - at < ENTRY_HEAD || len - at - ENTRY_HEAD < record[at + 6])
            return false;
        const uint8_t *e = record + at;
        out.push_back(
            {u16(e), (int16_t)u16(e + 2), u16(e + 4), std::string((const char *)e + ENTRY_HEAD, e[6])});
        at += ENTRY_HEAD + e[6];
    }
    return at == len;
}

void rules_loading(void)
{
    memset(s_game, 0, sizeof s_game);
}

void rules_load_record(const uint8_t *record, uint32_t len)
{
    std::vector<Entry> es;
    entries(record, len, es);
    for (const Entry &e : es) {
        int k = slot(e.number);
        if (k >= 0 && valid(k, e.value))
            s_game[k] = e.value;
        else /* (one that is RULE_REQUIRED never comes here: svx.cpp refused the file) */
            log_msg(LOG_WARN,
                    "the saved game plays with the rule option %s:%d, which this OpenCol does not have: "
                    "it plays by the original's rule",
                    e.name.c_str(), e.value);
    }
}

void rules_loaded(void)
{
    limits_follow_rules();
    log_rules("a loaded game");
}

extern "C" int rules_record_known(const uint8_t *record, uint32_t len)
{
    std::vector<Entry> es;
    if (!entries(record, len, es))
        return -1;
    for (const Entry &e : es) {
        int k = slot(e.number);
        if ((e.flags & RULE_REQUIRED) && (k < 0 || !valid(k, e.value)))
            return 0;
    }
    return 1;
}

extern "C" int rules_record_required(const uint8_t *record, uint32_t len)
{
    std::vector<Entry> es;
    entries(record, len, es);
    for (const Entry &e : es)
        if (e.flags & RULE_REQUIRED)
            return 1;
    return 0;
}

extern "C" void rules_record_text(const uint8_t *record, uint32_t len, int needs, char *out, int size)
{
    std::vector<Entry> es;
    std::string t;
    entries(record, len, es);
    for (const Entry &e : es)
        if (!needs)
            t += (t.empty() ? "" : ",") + e.name + ":" + std::to_string(e.value);
        else if (e.flags & RULE_REQUIRED)
            t += (t.empty() ? "rule:" : ",rule:") + e.name;
    if (size > 0)
        snprintf(out, (size_t)size, "%s", t.c_str());
}

extern "C" int port_set_rule(const char *name, int value)
{
    int k = named(name);
    if (k < 0 || !valid(k, value))
        return 0;
    s_game[k] = s_chosen[k] = (int16_t)value;
    limits_follow_rules();
    return 1;
}

extern "C" int port_rule(const char *name)
{
    const RuleInfo *r = rule_named(name);
    return r ? rule(r->id) : -1;
}
