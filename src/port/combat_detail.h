/* combat_detail.h -- the full combat analysis: every step of a fight's two strengths, as the game
 * applies them, and the odds. In the port's memory, outside the 1994's; plain C, for the game's
 * files.
 *
 * The original's Combat Analysis (combat_analysis.cpp) lists a line for each bit of
 * g_combat_flags: the bonuses the manual names, each at its nominal size (Fortified +50% beside a
 * hill's +50%, though the two are added before they multiply), and leaves out what the rules do
 * unseen: the difficulty's bonus to the human, the easy levels' handicaps, a colonist's halving
 * against soldiers, the Crown's regulars, a tribe's attack on a nation's last colony. It shows
 * no total and no odds. The full analysis has a line for every step that changed a strength, by
 * how much it changed it there (the step's share, so the lines multiply to the total), then each
 * side's combat strength and the attacker's chance to win.
 *
 * The strengths are in eighths, as get_combat makes them (a soldier's attack of 2 is 16); a step
 * is noted with the strength before it and after it, and a step that changed nothing is not.
 * Noting reads and writes nothing of the game's: the gate's games play as they did.
 *
 * opencol shows it when Settings > Interface says so (combat-analysis=full; on by default), the
 * difficulty level's steps among them unless combat-difficulty=off; the tests' program shows the
 * original's. */
#ifndef PORT_COMBAT_DETAIL_H
#define PORT_COMBAT_DETAIL_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* what a step is: the line's words and icon */
enum CombatNote {
    NOTE_MUSKETS,      /* a colonist defending with Paul Revere's muskets */
    NOTE_DAMAGED,      /* damaged artillery: 2 less */
    NOTE_VETERAN,      /* a veteran soldier or dragoon */
    NOTE_DRAKE,        /* a privateer with Francis Drake */
    NOTE_CARGO,        /* a ship's cargo */
    NOTE_SETTLEMENT,   /* a village's walls */
    NOTE_COLONY,       /* a colony, or its stockade, fort or fortress */
    NOTE_TERRAIN,      /* the defender's terrain */
    NOTE_FORTIFIED,    /* the defender fortified */
    NOTE_AMBUSH,       /* the attacker's ambush: the defender's terrain */
    NOTE_ATTACK_BONUS, /* every attack's +50% */
    NOTE_DIFFICULTY,   /* the level's bonus to the human, its handicaps and Discoverer's double */
    NOTE_FATIGUE,      /* an attack with less than a full move */
    NOTE_ARTILLERY_IN_OPEN,
    NOTE_SPAIN,   /* Spain against a native settlement */
    NOTE_UNARMED, /* a unit that is not a soldier against one that is */
    NOTE_ARTILLERY_VS_RAID,
    NOTE_BOMBARD, /* the War of Independence's bombardment of a colony */
    NOTE_TORY_UNREST,
    NOTE_REBEL_UNREST,
    NOTE_REGULARS,    /* the Crown's regulars in the open, by the level */
    NOTE_EARLY_YEARS, /* the easy levels: an attack on the player's colony in the first 80 turns */
    NOTE_LAST_COLONY, /* a tribe cannot take a nation's last colony */
    NOTE_MAIN_COLONY, /* the player's colony with half his people */
    NOTE_COUNT
};

/* side's strength begins (get_combat; side 0 the attacker, 1 the defender), its notes emptied:
 * base is the unit's own strength, in eighths */
void combat_note_base(int side, int base);
/* a step of side's strength, from before to after (eighths); nothing when they are equal */
void combat_note(int side, int note, int before, int after);
/* get_defense's place and fortification, which it adds into one bonus before multiplying: noted
 * as the two steps they are, str the unit's strength before them and bonus their sum (the
 * defender's g_combat_flags say which they are) */
void combat_note_defence(int str, int bonus);
/* side's strength as its last step left it (its own when no step changed it): the strength the
 * game fought with, which the rules tests check the steps against */
int combat_note_total(int side);
/* side's steps for the tests, a (note, before, after) triple each, up to max of them; returns how
 * many it has */
int combat_note_steps(int side, int *out, int max);

/* whether the analysis shown is the full one (Settings > Interface) */
int combat_detail_shown(void);
void combat_detail_show(int on);
/* whether the full analysis lists the difficulty level's steps (NOTE_DIFFICULTY; Settings >
 * Interface, on by default): off, they still count in the strengths and the odds, unlisted */
int combat_difficulty_shown(void);
void combat_difficulty_show(int on);
/* the full analysis window, in place of the original's: u0 attacks u1 on square x, y; attack and
 * defence the strengths the roll was drawn on, held 1 when the attack could not win whatever the
 * roll (braves against a player's artillery) */
void combat_detail_window(int16_t u0, int16_t u1, int16_t x, int16_t y, int16_t colony, int16_t settlement,
                          int16_t attack, int16_t defence, int16_t held);
#ifdef __cplusplus
}
#endif
#endif
