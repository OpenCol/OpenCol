/* rules.h -- OpenCol's rule options (docs/rules-plan.md, docs/proposals/rule-options.md): the
 * changes to the game's rules a player may choose, each with a default decided with the community.
 *
 * Each option is a line of the table (rules.cpp): a stable number (never reused), its name in
 * OPENCOL.INI, how many values it has, its default, what kind of change it is, and what it does.
 * Its value 0 is always the original's rule. With every option at 0 the game is the original's
 * (Classic), and the gate proves it. The default is only what OPENCOL.INI is given when it has no
 * line for the option (ini_rules_lines): a player's line is never changed. At the change the original's lines stay as they were, beside the option's:
 *
 *     if (rule(RULE_X))
 *         the option's lines;
 *     else
 *         the original's lines;
 *
 * Two sets of values, both in the port's memory, never in the original's 1 MB:
 *   the game's    what rule() answers: the game being played. A new game takes the chosen set
 *                 (rules_new_game); a loaded game takes its saved game's RULE chunk, or every
 *                 original value for a save without one (rules_loading, rules_load_record). Nothing
 *                 else changes it: the rules are kept from a game's start to its end.
 *   the chosen    what the next new game takes: OPENCOL.INI's [Rules], a NAME = VALUE line each (only the
 *                 options that differ), read when opencol starts (settings.cpp). */
#ifndef PORT_RULES_H
#define PORT_RULES_H
#include <stdint.h>

enum Rule {
    /* 1: a human's Custom House keeps a good Parliament boycotts in store, and sells it again when
     * the boycott ends; after the Declaration it sells everything. 0, the original's: it sells a
     * ticked good, boycott or not (issue #19) */
    RULE_CUSTOM_HOUSE_OBEYS_BOYCOTTS = 1,
    /* 1: a computer player's ship or wagon train loading goods in its colony takes what it
     * planned (load_goods): of the horses only those past 25 short of the warehouse's limit, of
     * the tools and muskets those past 100, of the food 10 less below 110. 0, the original's: it
     * takes up to 100 of the good whatever it planned, a 1994 bug */
    RULE_AI_LOADS_WHAT_IT_PLANS = 2,
    /* 1: a stockade, fort or fortress no longer keeps 3 colonists in a human's colony: they may
     * leave it as from any colony, and the last one abandons it (FreeCol's own rules). 0, the
     * original's: none may leave a colony of 3 or fewer behind walls, so it is never abandoned
     * (issue #18) */
    RULE_COLONISTS_MAY_LEAVE_STOCKADES = 3,
    /* (4 to 7: the options of trade routes, ships leaving abandoned colonies, the king's whole
     * army and a go-to's move to sail, on their way: never another's) */
    /* 1: each land unit sails on a ship of its own (units/passengers.cpp): one boarding at sea takes
     * the first of its nation's ships there with room, one boarding in port the first ship to
     * leave, and a ship leaving takes its own passengers, then those of no ship. 0, the
     * original's: a ship leaving takes whoever the square holds while it has room, another ship's
     * passengers too, in Europe's arrivals as at sea (issue #8) */
    RULE_PASSENGERS_STAY_ABOARD = 8,
    /* (9: natives-offer-peace-again, on its way: never another's) */
    /* 1: a colony's hammers past its build's cost, and a nation's bells past its Founding
     * Father's, are kept for the next, at most those of the turn that finished it
     * (new_turn_colony, add_liberty). 0, the original's: finishing a build sets its hammers to
     * 0, and a father joining the bells. A warehouse's overflow is lost alike at both */
    RULE_HAMMERS_AND_BELLS_CARRY_OVER = 10,
    /* (11: beaten-ship-sinks-alone, made a fix for everyone (issue #31): never another's) */
    /* 1: a human's pioneer may plant forest on open land that is not plowed (Orders > Plant
     * Forest, units/planting.cpp): after the turns clearing that forest takes (halved for a
     * Hardy Pioneer) and 20 tools, the square becomes the forest of its land; a road stays. 0, the
     * original's: a forest once cleared never grows back (issue #58) */
    RULE_PIONEERS_PLANT_FOREST = 12,
    /* 1: the game's limits raised past the DOS memory's (game_limits.cpp, limits_follow_rules):
     * 2,000 units (1,992 for the computer players and the natives), 1,000 a European nation, 100
     * colonies, 50 a nation. 0, the original's: 300 units (292), 200 a nation, 48 colonies, 38 a
     * nation (OPCOL-85). 1 by default */
    RULE_RAISED_LIMITS = 13,
    /* 1: once the War of Independence is won (GAMEFLAG_REVOLUTION_WON) a human may found new
     * colonies and join units to colonies again (Build Colony, B: orders_build,
     * independence_bars_colonies). 0, the original's: NOCOLONIESEITHER refuses it from the
     * Declaration to the end of the game, the war won or not (OPCOL-102). 1 by default */
    RULE_COLONIES_AFTER_INDEPENDENCE = 14,
    /* 1: once the War of Independence is won (GAMEFLAG_REVOLUTION_WON) a human's ships may sail to
     * Europe and back again (independence_bars_europe: Orders > Sail to Europe, the port list's
     * Europe, the high seas, a go-to ending on a sea lane). 0, the original's: EUROPENOTLEAVE
     * refuses it from the Declaration to the end of the game, the war won or not (OPCOL-103). 1 by
     * default */
    RULE_EUROPE_AFTER_INDEPENDENCE = 15,
    /* (16: traderoute-topup, on its way: never another's) */
    /* 1: a trade route unloading at a colony (attempt_cargo_to_colony with the colony window
     * closed) puts in only what the warehouse holds, food not capped; the rest stays aboard for
     * the next stop. 0, the original's: it unloads everything and what is past the warehouse
     * spoils at the end of the turn (issue #21) */
    RULE_TRADEROUTE_UNLOAD_CAP = 17,
};

/* what an option changes, which decides whether a saved game needs it (rules-plan.md):
 *   RULE_CHOICE      it only takes away a choice the player has anyway: a game played with it
 *                    could have been played in the original. An OpenCol without it loads the game
 *                    and plays it by the original's rule.
 *   RULE_SIMULATION  it changes what the game does: an OpenCol without it refuses the game. */
enum RuleKind { RULE_CHOICE, RULE_SIMULATION };

struct RuleInfo {
    Rule id;
    const char *name; /* in OPENCOL.INI's [Rules], the log and a saved game's INFO */
    int16_t values;   /* 0 (the original's) up to values - 1 */
    int16_t initial;  /* the value a new OPENCOL.INI writes for it: its default, decided with the
                       * community for each option (docs/VISION.md). 0 keeps the original's rule */
    RuleKind kind;
    const char *description; /* what a value other than 0 does, a sentence or two */
};

/* the game's value of the option: 0 is the original's rule */
int rule(Rule r);
/* the table: the k-th option (0 up), nullptr past the last */
const RuleInfo *rule_info(int k);
/* the option named name (OPENCOL.INI's), nullptr for none */
const RuleInfo *rule_named(const char *name);

/* the game's set as text, NAME:VALUE,... (the options that differ, in the table's order); "" for
 * the original's rules. The log, a crash report and a saved game's INFO show it so. */
const char *rules_text(void);

/* the chosen set from OPENCOL.INI's [Rules] (settings.cpp joins its lines so): NAME:VALUE items, NAME alone meaning 1, split by
 * commas. A name or value this OpenCol does not know is left out and logged; returns how many were */
int rules_choose(const char *text);
/* a new game begins (start_new_game): it takes the chosen set, or the original's rules while a
 * session is recorded (OPENCOL_RECORD: the original replays it); logged */
void rules_new_game(void);

/* ---- in a saved game: the stream's OpenCol part record, an .SVX's RULE chunk
 *   u16 entries, then per entry: u16 number, i16 value, u16 flags (RULE_REQUIRED: its kind is
 *   RULE_SIMULATION), u8 the name's length, the name (ASCII, no NUL). Only the options that
 *   differ; none, no record. The number is what a reader goes by; the name is for people (a
 *   refusal, the log) when the reader does not have the option. */
enum { RULE_REQUIRED = 1 };
/* the game's set as that record's bytes into out (size bytes at most): its length, 0 when every
 * option is the original's (the game writes no record) */
uint32_t rules_record(uint8_t *out, uint32_t size);
/* a load begins: every option at the original's (an original's save has no record) */
void rules_loading(void);
/* a saved game's record: its known options set; an unknown one that is not RULE_REQUIRED is
 * logged and played by the original's rule */
void rules_load_record(const uint8_t *record, uint32_t len);
/* the load is over: the game's rules logged */
void rules_loaded(void);

extern "C" {
/* for svx.cpp: 1 when this OpenCol can play a saved game's RULE record (every RULE_REQUIRED entry
 * is an option it has, at a value it has), 0 when it must refuse the game, -1 when the record is
 * not one */
int rules_record_known(const uint8_t *record, uint32_t len);
/* 1 when the record holds a RULE_REQUIRED entry (its chunk is then REQUIRED) */
int rules_record_required(const uint8_t *record, uint32_t len);
/* the record's options as NAME:VALUE,... into out (size bytes), the names as the record has them;
 * with needs, only its RULE_REQUIRED ones, as INFO's features: rule:NAME,... */
void rules_record_text(const uint8_t *record, uint32_t len, int needs, char *out, int size);

/* the tests' (tests/rules): an option set by its name in the game being played and for the next
 * new game; 0 for a name not in the table or a value it does not have */
int port_set_rule(const char *name, int value);
/* the game's value of the option named name; -1 for no such option */
int port_rule(const char *name);
}
#endif
