/* map_layers.cpp -- what an .MPX places beyond the .MP's planes (map_layers.h). */
#define MSC_IMPL
#include <string.h>
#include <string>
#include <vector>
#include "dos_files.h" /* (the C++ library before port.h's macros) */
#include "port.h"
#include "map_layers.h"
#include "mpx.h"

struct Village {
    int16_t tribe, x, y, capital;
};
static std::vector<uint8_t> s_plane[LAYERS];
static bool s_has[LAYERS];
static int16_t s_w, s_h;
static int16_t s_start[4][2] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}}; /* computed */
static std::vector<Village> s_villages;
static std::vector<uint8_t> s_improvements; /* empty: none */
static std::vector<MpxUnit> s_units;
static bool s_units_instead[4];
static int s_year;
static MpxNation s_nation[4];

extern "C" void map_layers_clear(void)
{
    for (int l = 0; l < LAYERS; l++) {
        s_plane[l].clear();
        s_has[l] = false;
    }
    for (auto &s : s_start)
        s[0] = s[1] = -1;
    s_villages.clear();
    s_improvements.clear();
    s_units.clear();
    memset(s_units_instead, 0, sizeof s_units_instead);
    s_year = 0;
    memset(s_nation, 0, sizeof s_nation);
    s_w = s_h = 0;
}

/* the .MPX's layers into the tables (mpx_read_layers, the editor's reader too): true when they
 * are a w x h map's */
static bool parse(const std::vector<uint8_t> &mpx, int16_t w, int16_t h)
{
    MpxLayers l;
    if (mpx_read_layers(mpx.data(), (uint32_t)mpx.size(), w, h, &l) != OCF_OK)
        return false;
    uint32_t cells = (uint32_t)w * (uint32_t)h;
    const uint8_t *planes[LAYERS] = {l.resources, l.rumours};
    for (int k = 0; k < LAYERS; k++)
        if (planes[k]) {
            s_plane[k].assign(planes[k], planes[k] + cells);
            s_has[k] = true;
        }
    if (l.has_starts)
        memcpy(s_start, l.starts, sizeof s_start);
    for (uint16_t i = 0; i < l.n_villages; i++) {
        const MpxVillage &v = l.villages[i];
        s_villages.push_back({v.tribe, v.x, v.y, v.capital});
    }
    if (l.improvements)
        s_improvements.assign(l.improvements, l.improvements + cells);
    if (l.has_units) {
        s_units.assign(l.units, l.units + l.n_units);
        for (int n = 0; n < 4; n++)
            s_units_instead[n] = l.unit_instead[n] != 0;
    }
    if (l.has_scenario) {
        s_year = l.year;
        memcpy(s_nation, l.nations, sizeof s_nation);
    }
    mpx_free_layers(&l);
    return true;
}

extern "C" int map_layers_load(const char *map_name)
{
    map_layers_clear();
    std::string name = map_name;
    size_t dot = name.find_last_of('.');
    name = (dot == std::string::npos ? name : name.substr(0, dot)) + ".MPX";
    std::vector<uint8_t> mpx;
    if (!dos_read_whole(name.c_str(), mpx))
        return 0;
    if (!parse(mpx, g_map_size.w, g_map_size.h)) {
        map_layers_clear();
        return -1;
    }
    s_w = g_map_size.w;
    s_h = g_map_size.h;
    bool any = s_has[0] || s_has[1] || !s_villages.empty() || !s_improvements.empty() || !s_units.empty();
    for (int n = 0; n < 4; n++)
        any = any || s_start[n][0] >= 0 || s_units_instead[n] || s_nation[n].set;
    any = any || s_year;
    return any;
}

extern "C" const char *map_mpx_refusal(const char *map_name)
{
    std::string name = map_name;
    size_t dot = name.find_last_of('.');
    name = (dot == std::string::npos ? name : name.substr(0, dot)) + ".MPX";
    std::vector<uint8_t> mpx;
    if (!dos_read_whole(name.c_str(), mpx))
        return nullptr;
    uint8_t *mp = nullptr, *mpp = nullptr;
    uint32_t mp_len = 0, mpp_len = 0;
    int err = mpx_to_mp(mpx.data(), (uint32_t)mpx.size(), &mp, &mp_len, &mpp, &mpp_len);
    free(mp);
    free(mpp);
    return err == OCF_OK ? nullptr : mpx_error(err);
}

static const uint8_t *s_lent[LAYERS]; /* map_layers_lend's, while s_lending */
static int16_t s_lent_w, s_lent_h;
static bool s_lending;

extern "C" void map_layers_lend(const uint8_t *resources, const uint8_t *rumours, int16_t w, int16_t h)
{
    s_lent[LAYER_RESOURCES] = resources;
    s_lent[LAYER_RUMOURS] = rumours;
    s_lent_w = w;
    s_lent_h = h;
    s_lending = true;
}

extern "C" void map_layers_unlend(void)
{
    s_lending = false;
}

extern "C" int16_t map_layer_at(int layer, int16_t x, int16_t y)
{
    if (s_lending) {
        if (layer < 0 || layer >= LAYERS || !s_lent[layer] || x < 0 || y < 0 || x >= s_lent_w
            || y >= s_lent_h)
            return -1;
        return s_lent[layer][(size_t)y * s_lent_w + x] ? 1 : 0;
    }
    if (layer < 0 || layer >= LAYERS || !s_has[layer] || x < 0 || y < 0 || x >= s_w || y >= s_h)
        return -1;
    return s_plane[layer][(size_t)y * s_w + x] ? 1 : 0;
}

extern "C" int map_layer_start(int16_t european, int16_t *x, int16_t *y)
{
    if (european < 0 || european > 3 || s_start[european][0] < 0)
        return 0;
    *x = s_start[european][0];
    *y = s_start[european][1];
    return 1;
}

extern "C" int map_layer_villages(void)
{
    return (int)s_villages.size();
}

extern "C" void map_layer_village(int i, int16_t *tribe, int16_t *x, int16_t *y, int16_t *capital)
{
    const Village &v = s_villages[(size_t)i];
    *tribe = v.tribe;
    *x = v.x;
    *y = v.y;
    *capital = v.capital;
}

extern "C" const uint8_t *map_layer_improvements(void)
{
    return s_improvements.empty() ? nullptr : s_improvements.data();
}

extern "C" int map_layer_units(void)
{
    return (int)s_units.size();
}

extern "C" void map_layer_unit(int i, int16_t *nation, int16_t *type, int16_t *spec, int16_t *x, int16_t *y)
{
    const MpxUnit &u = s_units[(size_t)i];
    *nation = u.nation;
    *type = u.type;
    *spec = u.spec;
    *x = u.x;
    *y = u.y;
}

extern "C" int map_layer_units_instead(int16_t european)
{
    return european >= 0 && european < 4 && s_units_instead[european];
}

extern "C" int map_layer_year(void)
{
    return s_year;
}

extern "C" int map_layer_nation(int16_t european, int16_t *tax, int32_t *gold, uint32_t *fathers)
{
    if (european < 0 || european > 3)
        return 0;
    *tax = s_nation[european].tax;
    *gold = s_nation[european].gold;
    *fathers = s_nation[european].fathers;
    return s_nation[european].set;
}

extern "C" const uint8_t *map_layer_plane(int layer, uint32_t *n)
{
    *n = 0;
    if (layer < 0 || layer >= LAYERS || !s_has[layer])
        return nullptr;
    *n = (uint32_t)s_plane[layer].size();
    return s_plane[layer].data();
}

extern "C" int map_layer_set_plane(int layer, const uint8_t *data, uint32_t n)
{
    if (layer < 0 || layer >= LAYERS || n != (uint32_t)g_map_size.w * (uint32_t)g_map_size.h)
        return 0;
    s_w = g_map_size.w;
    s_h = g_map_size.h;
    s_plane[layer].assign(data, data + n);
    s_has[layer] = true;
    return 1;
}
