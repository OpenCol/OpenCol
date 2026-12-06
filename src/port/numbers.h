/* numbers.h -- typed numbers for the port's own interfaces: a nation, a village, a unit, a good, a
 * job, a founding father, each a struct of one int16_t, so the compiler refuses one where another
 * is asked (a village for a nation, a good for a job, the arguments swapped). The same two bytes
 * as the int16_t they wrap, passed the same way; the game's records keep their plain fields
 * (records.h).
 *
 *     village_note_skill(nation_num(nation), job_num(skill));
 *     int16_t n = num.v;
 *
 * A number is the entry's index now, as the game's code passes it: not an id, which names an
 * entity for the whole game (side_tables.h's entity_id). Code on api.h holds handles instead
 * (oc::UnitRef, ...), the same index typed.
 *
 * Plain C, for the game's files: C compares and indexes by `.v`; C++ also has == and !=. */
#ifndef PORT_NUMBERS_H
#define PORT_NUMBERS_H
#include <stdint.h>

typedef struct NationNum {
    int16_t v; /* NATION_*: 0-3 European, 4-11 a tribe's (tribe + NATION_EUROPEAN_COUNT) */
} NationNum;
typedef struct VillageNum {
    int16_t v; /* a native settlement, g_settlements' index */
} VillageNum;
typedef struct UnitNum {
    int16_t v; /* g_units' index */
} UnitNum;
typedef struct GoodsNum {
    int16_t v; /* GOODS_*; -1 none */
} GoodsNum;
typedef struct JobNum {
    int16_t v; /* JOB_*; -1 none */
} JobNum;
typedef struct FatherNum {
    int16_t v; /* FATHER_* */
} FatherNum;

static inline NationNum nation_num(int16_t v)
{
    NationNum n = {v};
    return n;
}
static inline VillageNum village_num(int16_t v)
{
    VillageNum n = {v};
    return n;
}
static inline UnitNum unit_num(int16_t v)
{
    UnitNum n = {v};
    return n;
}
static inline GoodsNum goods_num(int16_t v)
{
    GoodsNum n = {v};
    return n;
}
static inline JobNum job_num(int16_t v)
{
    JobNum n = {v};
    return n;
}
static inline FatherNum father_num(int16_t v)
{
    FatherNum n = {v};
    return n;
}

#ifdef __cplusplus
extern "C++" { /* the operators keep C++ linkage when a C header includes this one */
#define PORT_NUMBER_EQ(T)                                                                                    \
    inline bool operator==(T a, T b)                                                                         \
    {                                                                                                        \
        return a.v == b.v;                                                                                   \
    }                                                                                                        \
    inline bool operator!=(T a, T b)                                                                         \
    {                                                                                                        \
        return a.v != b.v;                                                                                   \
    }
PORT_NUMBER_EQ(NationNum)
PORT_NUMBER_EQ(VillageNum)
PORT_NUMBER_EQ(UnitNum)
PORT_NUMBER_EQ(GoodsNum)
PORT_NUMBER_EQ(JobNum)
PORT_NUMBER_EQ(FatherNum)
#undef PORT_NUMBER_EQ
}
#endif

#endif
