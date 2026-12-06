/* summary.h -- a European nation's holdings in one record: a read-only report written on api.h
 * alone (summary.cpp). Nothing in the game shows it yet; the rules tests read it and check it
 * against the records (tests/rules/test_api.py). */
#ifndef FEATURES_SUMMARY_H
#define FEATURES_SUMMARY_H
#include <stdint.h>

/* C layout, read by the tests (tests/rules/test_api.py, NationSummary) */
struct NationSummary {
    int16_t colonies;  /* its colonies */
    int16_t colonists; /* the colonists at work in them */
    int16_t food;      /* the food in their storehouses */
    int16_t units;     /* its units, ships included */
    int16_t ships;
    int16_t on_map;   /* its units on the map, not in Europe or on a voyage */
    int16_t missions; /* the villages with its mission */
    int16_t explored; /* the squares of the map it has explored */
    int32_t gold;
    char largest[24]; /* the name of its most populous colony (the first of equals), "" for none */
};

extern "C" {
/* nation n's (0-3) summary into *out: 1, or 0 for no such nation */
int16_t nation_summary(int16_t n, NationSummary *out);
}
#endif
