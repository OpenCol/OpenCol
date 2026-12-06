/* mpx.h -- the .MPX map (docs/proposals/svx-mpx.md), version 1: the .MP's planes and its villages.
 *
 * Chunks (ocf.h): HEAD (w, h: u16 each), TERR (the terrain plane, w*h bytes), FEAT and CONT (the
 * feature and continent planes, KEEP, written only when a byte is set: a new game clears the one
 * and numbers the other again), VILL (the villages, REQUIRED: in version 1 the text of a .MPP as
 * the game reads it, one section per tribe, "x, y" lines, the capital first), INFO last.
 *
 * The editor and the game keep naming a map NAME.MP, as the original did; its file is NAME.MPX,
 * else the original's NAME.MP and NAME.MPP. When the game reads NAME.MP or NAME.MPP and NAME.MPX
 * is there, the DOS layer serves the .MPX's bytes as those files' (dos.cpp): the game's own
 * loading reads what it always read. C and C++ (the editor is C). */
#ifndef PORT_MPX_H
#define PORT_MPX_H
#include <stdint.h>
#include "ocf.h"

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 8)     /* as mpx.cpp lays them out, whatever packing the includer set */
enum { MPX_VERSION = 4 }; /* the .MP's own version, which the projection writes */

/* What a map places beyond the .MP's planes (src/port/map_layers.h, step 7): RSRC, RUMR, STRT and
 * VILL version 2. A layer the map does not have is NULL (resources, rumours), has_starts 0 or
 * has_villages 0; a start of -1, -1 is the computed one.
 * Step 8 (docs/proposals/mpx-scenario.md): IMPR, the roads and plowed squares (w*h bytes, the
 * feature plane's MAP1_ROAD and MAP1_PLOWED bits; NULL: none), and UNIT, units placed for the
 * European nations (has_units 0: none), each nation's placed units instead of its standard
 * start (unit_instead 1) or as well as it (0). */
typedef struct MpxUnit {
    uint8_t nation, type; /* 0-3; UNIT_COLONISTS .. UNIT_MAN_O_WAR (units.h) */
    uint8_t spec;         /* the job (jobs.h), or MPX_SPEC_AS_CREATED: create_unit's */
    int16_t x, y;
} MpxUnit;
enum { MPX_SPEC_AS_CREATED = 0xff };
/* Step 9 (mpx-scenario.md): SCEN, the start year (0: the game's 1492) and what each European
 * nation starts with where the scenario sets it (set: MPX_SET_GOLD, _TAX, _FATHERS); the others
 * keep the new game's. */
typedef struct MpxNation {
    uint8_t set, tax;
    int32_t gold;
    uint32_t fathers; /* bit f: Founding Father f (fathers.h) in its Congress */
} MpxNation;
enum { MPX_SET_GOLD = 1, MPX_SET_TAX = 2, MPX_SET_FATHERS = 4 };
typedef struct MpxVillage {
    uint8_t tribe, capital; /* 0-7, the original's order; 1: the tribe's capital */
    int16_t x, y;
} MpxVillage;
typedef struct MpxLayers {
    uint8_t *resources, *rumours; /* w*h bytes each, row by row: 0 or 1 */
    int has_starts;
    int16_t starts[4][2];
    int has_villages;
    uint16_t n_villages;
    MpxVillage *villages;
    uint8_t *improvements;
    int has_units;
    uint8_t unit_instead[4];
    uint16_t n_units;
    MpxUnit *units;
    int has_scenario;
    uint16_t year;
    MpxNation nations[4];
} MpxLayers;
/* beyond ocf.h's errors: an .MP that is not one, an .MPX whose chunks are not a map's */
enum { MPX_E_MP = 48, MPX_E_LAYOUT };
/* an error of these functions in words for the player: ocf_error's, and these two */
const char *mpx_error(int err);

/* a map as an .MPX in w: its size, its three planes (w*h bytes each; features and continents may
 * be NULL), its villages' .MPP text (NULL or len 0: none), and writer for INFO ("OpenCol 0.6.0",
 * or NULL: no INFO). OCF_OK, or why not. */
int mpx_from_planes(int16_t w, int16_t h, const uint8_t *terrain_plane, const uint8_t *feature_plane,
                    const uint8_t *continent_plane, const char *villages, uint32_t villages_len,
                    const char *writer, OcfWriter *out);
/* the same with the layers (NULL: none) */
int mpx_from_map(int16_t w, int16_t h, const uint8_t *terrain_plane, const uint8_t *feature_plane,
                 const uint8_t *continent_plane, const char *villages, uint32_t villages_len,
                 const MpxLayers *layers, const char *writer, OcfWriter *out);
/* an .MPX's layers, for a w x h map, in buffers mpx_free_layers frees: OCF_OK, or why not (a
 * layer of another size: MPX_E_LAYOUT) */
int mpx_read_layers(const uint8_t *mpx, uint32_t len, int16_t w, int16_t h, MpxLayers *out);
void mpx_free_layers(MpxLayers *layers);
/* an .MP's bytes (and its .MPP's, or NULL) as an .MPX in w */
int mpx_from_mp(const uint8_t *mp, uint32_t len, const char *villages, uint32_t villages_len,
                const char *writer, OcfWriter *out);
/* an .MPX as the .MP the game reads (*mp) and its villages' .MPP (*mpp, NULL when it has none),
 * in buffers the caller frees (free): OCF_OK, or why not */
int mpx_to_mp(const uint8_t *mpx, uint32_t len, uint8_t **mp, uint32_t *mp_len, uint8_t **mpp,
              uint32_t *mpp_len);
#pragma pack(pop)

#ifdef __cplusplus
}
#endif
#endif
