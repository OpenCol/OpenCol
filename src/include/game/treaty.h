/* treaty.h -- bits of the flag byte between two nations (get_treaty / set_treaty, Nation.rel[]).
 *
 * treaty_on and treaty_off set or clear bits on both rows at once. The names come from what sets
 * and reads each bit: CONTACT is set at the first meeting (the woodcut and welcome play while it
 * is clear); PEACE is set by SIGNTREATY and INDIANPEACE and cleared by CANCELTREATY, DECLAREWAR
 * and KINGNEWWAR; "at war" is spelled CONTACT without PEACE. KING_WAR is the King's war
 * (KINGNEWWAR), cleared 16 turns after it began; PIRACY is set when a privateer attacks and
 * cleared when the privateers withdraw. 0x01, 0x02, 0x04 and 0x08 are not named yet.
 */
#ifndef TREATY_H
#define TREATY_H

#define TREATY_KING_WAR 0x10
#define TREATY_CONTACT  0x20
#define TREATY_PEACE    0x40
#define TREATY_PIRACY   0x80

/* met and not at peace: at war */
#define TREATY_AT_WAR(t) (((t) & (TREATY_CONTACT | TREATY_PEACE)) == TREATY_CONTACT)

#endif
