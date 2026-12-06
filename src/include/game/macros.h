/* macros.h -- the macros the decomp's module files define for themselves, the commonest
 * definition of each (first imported from decomp/src). */
#ifndef PORT_MACROS_H
#define PORT_MACROS_H
#undef ABS
#define ABS(d) ((d) > 0 ? (d) : MSC_INT(d, ~(d) + 1))
#undef ABSDIFF
#define ABSDIFF(a, b)                                                                                        \
    (MSC_INT2(a, b, (a) - (b)) > 0 ? MSC_INT2(a, b, (a) - (b))                                               \
                                   : MSC_INT2(a, b, ~MSC_INT2(a, b, (a) - (b)) + 1))
#undef C4203_STAND_IN
#define C4203_STAND_IN 0
#undef COLONY_CHANGED
#define COLONY_CHANGED(c) (*(uint16_t *)&(c)->changed)
#undef EMIT
#define EMIT()                                                                                               \
    if (pass2 != 0) {                                                                                        \
        draw_string(line1, col1, row + 6, g_colour_table[0]);                                                \
        draw_string_right(vall, sidexk + 0x50, row + 6, g_colour_table[1]);                                  \
        row += 0x14;                                                                                         \
        col1 = sidexk;                                                                                       \
    } else                                                                                                   \
        count[side4]++;
#undef HI_BYTE
#define HI_BYTE(w) (((uint8_t *)&(w))[1])
#undef HUMAN
#define HUMAN(n) ((n) < NATION_EUROPEAN_COUNT && g_nation_text[n].control == CONTROL_HUMAN)
#undef MAX
#define MAX(a, b) ((a) >= (b) ? (a) : (b))
#undef MIN
#define MIN(a, b) ((a) <= (b) ? (a) : (b))
#undef abs
#define abs(x) ((x) > 0 ? (x) : MSC_INT(x, ~(x) + 1))
#undef max_gt
#define max_gt(a, b) (((a) > (b)) ? (a) : (b))
#undef max_lt
#define max_lt(a, b) ((a) < (b) ? (b) : (a))
#undef min_lt
#define min_lt(a, b) ((a) < (b) ? (a) : (b))
#endif
