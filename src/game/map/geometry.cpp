/* map/geometry.cpp -- distances and directions.
 *
 * From decomp/src/root_024c. */
#include "port.h"
#include "map/map.h"

int16_t minimax(int16_t value, int16_t lo, int16_t hi)
{
    value = max(value, lo);
    value = min(value, hi);
    return value;
}

void swap(int16_t *a, int16_t *b)
{
    int16_t t;

    t = *a;
    *a = *b;
    *b = t;
}

int16_t xy_dist(int16_t dx, int16_t dy)
{
    int16_t r;

    dx = dx > 0 ? dx : (int16_t)(~dx + 1);
    dy = dy > 0 ? dy : (int16_t)(~dy + 1);
    if (dx > dy)
        r = (dy >> 1) + dx;
    else
        r = (dx >> 1) + dy;
    return r;
}

int16_t map_dist(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    int16_t dx;
    int16_t dy;

    dx = (int16_t)(x1 - x2) > 0 ? (int16_t)(x1 - x2) : (int16_t)(~(x1 - x2) + 1);
    dy = (int16_t)(y1 - y2) > 0 ? (int16_t)(y1 - y2) : (int16_t)(~(y1 - y2) + 1);
    return xy_dist(dx, dy);
}

int16_t xy_dist_max(int16_t dx, int16_t dy)
{
    int16_t r;

    dx = dx > 0 ? dx : (int16_t)(~dx + 1);
    dy = dy > 0 ? dy : (int16_t)(~dy + 1);
    if (dx > dy)
        r = dx;
    else
        r = dy;
    return r;
}

int16_t map_dist_max(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    int16_t dx;
    int16_t dy;

    dx = (int16_t)(x1 - x2) > 0 ? (int16_t)(x1 - x2) : (int16_t)(~(x1 - x2) + 1);
    dy = (int16_t)(y1 - y2) > 0 ? (int16_t)(y1 - y2) : (int16_t)(~(y1 - y2) + 1);
    return xy_dist_max(dx, dy);
}

int16_t bearing_adjacent(int16_t a, int16_t b)
{
    int16_t r;

    r = 0;
    if ((((int16_t)(b + 1)) & 7) == a || (((int16_t)(b - 1)) & 7) == a)
        r = 1;
    return r;
}
