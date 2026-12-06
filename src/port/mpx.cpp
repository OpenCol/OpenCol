/* mpx.cpp -- the .MPX map (mpx.h). */
#include "mpx.h"
#include <stdlib.h>
#include <string.h>
#include <string>
#include "game/jobs.h"  /* JOB_COUNT */
#include "game/units.h" /* UNIT_SHIP_LAST */

extern "C" const char *mpx_error(int err)
{
    if (err == MPX_E_MP)
        return "not a map";
    if (err == MPX_E_LAYOUT)
        return "not laid out as a map (a part missing, out of place or the wrong size)";
    return ocf_error(err);
}

static bool any(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; p && i < n; i++)
        if (p[i])
            return true;
    return false;
}

extern "C" int mpx_from_planes(int16_t w, int16_t h, const uint8_t *terrain_plane,
                               const uint8_t *feature_plane, const uint8_t *continent_plane,
                               const char *villages, uint32_t villages_len, const char *writer,
                               OcfWriter *out)
{
    return mpx_from_map(w, h, terrain_plane, feature_plane, continent_plane, villages, villages_len, nullptr,
                        writer, out);
}

extern "C" int mpx_from_map(int16_t w, int16_t h, const uint8_t *terrain_plane, const uint8_t *feature_plane,
                            const uint8_t *continent_plane, const char *villages, uint32_t villages_len,
                            const MpxLayers *layers, const char *writer, OcfWriter *out)
{
    if (w <= 0 || h <= 0 || !terrain_plane)
        return MPX_E_MP;
    uint32_t n = (uint32_t)w * (uint32_t)h;
    ocf_begin(out, "OCMP");
    ocf_open(out, "HEAD", 1, OCF_REQUIRED);
    ocf_put_u16(out, (uint16_t)w);
    ocf_put_u16(out, (uint16_t)h);
    ocf_close(out);
    ocf_chunk(out, "TERR", 1, OCF_REQUIRED, terrain_plane, n);
    if (any(feature_plane, n))
        ocf_chunk(out, "FEAT", 1, OCF_KEEP, feature_plane, n);
    if (any(continent_plane, n))
        ocf_chunk(out, "CONT", 1, OCF_KEEP, continent_plane, n);
    if (villages && villages_len)
        ocf_chunk(out, "VILL", 1, OCF_REQUIRED, villages, villages_len);
    if (layers && layers->resources)
        ocf_chunk(out, "RSRC", 1, OCF_REQUIRED, layers->resources, n);
    if (layers && layers->rumours)
        ocf_chunk(out, "RUMR", 1, OCF_REQUIRED, layers->rumours, n);
    if (layers && layers->has_starts) {
        ocf_open(out, "STRT", 1, OCF_REQUIRED);
        ocf_put_u16(out, 4);
        for (int i = 0; i < 4; i++) {
            ocf_put_u16(out, (uint16_t)layers->starts[i][0]);
            ocf_put_u16(out, (uint16_t)layers->starts[i][1]);
        }
        ocf_close(out);
    }
    if (layers && layers->has_villages) {
        ocf_open(out, "VILL", 2, OCF_REQUIRED);
        ocf_put_u16(out, layers->n_villages);
        for (uint16_t i = 0; i < layers->n_villages; i++) {
            const MpxVillage &v = layers->villages[i];
            uint8_t tc[2] = {v.tribe, v.capital};
            ocf_put(out, tc, 2);
            ocf_put_u16(out, (uint16_t)v.x);
            ocf_put_u16(out, (uint16_t)v.y);
        }
        ocf_close(out);
    }
    if (layers && layers->improvements && any(layers->improvements, n))
        ocf_chunk(out, "IMPR", 1, OCF_REQUIRED, layers->improvements, n);
    if (layers && layers->has_units) {
        ocf_open(out, "UNIT", 1, OCF_REQUIRED);
        ocf_put(out, layers->unit_instead, 4);
        ocf_put_u16(out, layers->n_units);
        for (uint16_t i = 0; i < layers->n_units; i++) {
            const MpxUnit &u = layers->units[i];
            uint8_t b[4] = {u.nation, u.type, u.spec, 0};
            ocf_put(out, b, 4);
            ocf_put_u16(out, (uint16_t)u.x);
            ocf_put_u16(out, (uint16_t)u.y);
        }
        ocf_close(out);
    }
    if (layers && layers->has_scenario) {
        ocf_open(out, "SCEN", 1, OCF_REQUIRED);
        ocf_put_u16(out, layers->year);
        ocf_put_u16(out, 0);
        for (const MpxNation &nt : layers->nations) {
            uint8_t b[4] = {nt.set, (uint8_t)nt.tax, 0, 0};
            ocf_put(out, b, 4);
            ocf_put_u32(out, (uint32_t)nt.gold);
            ocf_put_u32(out, nt.fathers);
        }
        ocf_close(out);
    }
    if (writer) {
        std::string info = std::string("writer=") + writer + "\nfeatures=\n";
        ocf_chunk(out, "INFO", 1, OCF_KEEP, info.data(), (uint32_t)info.size());
    }
    return ocf_end(out);
}

extern "C" int mpx_from_mp(const uint8_t *mp, uint32_t len, const char *villages, uint32_t villages_len,
                           const char *writer, OcfWriter *out)
{
    if (len < 6)
        return MPX_E_MP;
    int16_t w = (int16_t)(mp[0] | mp[1] << 8), h = (int16_t)(mp[2] | mp[3] << 8);
    uint16_t ver = (uint16_t)(mp[4] | mp[5] << 8);
    if (ver != MPX_VERSION || w <= 0 || h <= 0)
        return MPX_E_MP;
    uint32_t n = (uint32_t)w * (uint32_t)h;
    if (len != 6 + 3 * n)
        return MPX_E_MP;
    return mpx_from_planes(w, h, mp + 6, mp + 6 + n, mp + 6 + 2 * n, villages, villages_len, writer, out);
}

static uint8_t *copy(const uint8_t *p, uint32_t n)
{
    uint8_t *c = (uint8_t *)malloc(n ? n : 1);
    if (c && n)
        memcpy(c, p, n);
    return c;
}

extern "C" int mpx_to_mp(const uint8_t *mpx, uint32_t len, uint8_t **mp, uint32_t *mp_len, uint8_t **mpp,
                         uint32_t *mpp_len)
{
    *mp = *mpp = nullptr;
    *mp_len = *mpp_len = 0;
    OcfReader rd;
    OcfChunk c, terr = {}, feat = {}, cont = {}, vill = {};
    int err = ocf_read(&rd, mpx, len, "OCMP"), n;
    if (err)
        return err;
    int16_t w = 0, h = 0;
    bool head = false, exact = false;
    while ((n = ocf_next(&rd, &c)) == 1) {
        OcfChunk *slot = ocf_is(&c, "TERR") ? &terr
            : ocf_is(&c, "FEAT")            ? &feat
            : ocf_is(&c, "CONT")            ? &cont
            : ocf_is(&c, "VILL")            ? &vill
                                            : nullptr;
        if (ocf_is(&c, "HEAD")) {
            OcfField f;
            ocf_fields(&f, &c);
            w = (int16_t)ocf_get_u16(&f);
            h = (int16_t)ocf_get_u16(&f);
            if (head || c.version != 1 || f.short_ || f.pos != f.len || w <= 0 || h <= 0)
                return c.version != 1 ? (int)OCF_E_NEWER : (int)MPX_E_LAYOUT;
            head = true;
        } else if (slot == &vill && c.version == 2) {
            if (!head || vill.data || exact) /* exact villages (map_layers.h): no .MPP to read */
                return MPX_E_LAYOUT;
            exact = true;
        } else if (slot) {
            if (!head || slot->data)
                return MPX_E_LAYOUT; /* before HEAD, or twice */
            if (c.version != 1)
                return OCF_E_NEWER;
            *slot = c;
        } else if (ocf_is(&c, "RSRC") || ocf_is(&c, "RUMR") || ocf_is(&c, "STRT") || ocf_is(&c, "IMPR")
                   || ocf_is(&c, "UNIT") || ocf_is(&c, "SCEN")) {
            if (c.version != 1) /* the layers: the new game's (map_layers.h), not the .MP's */
                return OCF_E_NEWER;
        } else if ((err = ocf_unknown(&rd, &c)) != 0)
            return err;
    }
    if (n < 0)
        return rd.err;
    uint32_t cells = (uint32_t)w * (uint32_t)h;
    if (!head || !terr.data || terr.len != cells || (feat.data && feat.len != cells)
        || (cont.data && cont.len != cells))
        return MPX_E_LAYOUT;
    uint8_t *out = (uint8_t *)calloc(6 + 3 * (size_t)cells, 1);
    if (!out)
        return OCF_E_FULL;
    out[0] = (uint8_t)w;
    out[1] = (uint8_t)(w >> 8);
    out[2] = (uint8_t)h;
    out[3] = (uint8_t)(h >> 8);
    out[4] = MPX_VERSION;
    memcpy(out + 6, terr.data, cells);
    if (feat.data)
        memcpy(out + 6 + cells, feat.data, cells);
    if (cont.data)
        memcpy(out + 6 + 2 * cells, cont.data, cells);
    if (vill.data && !(*mpp = copy(vill.data, vill.len))) {
        free(out);
        return OCF_E_FULL;
    }
    *mpp_len = vill.data ? vill.len : 0;
    *mp = out;
    *mp_len = 6 + 3 * cells;
    return OCF_OK;
}

extern "C" void mpx_free_layers(MpxLayers *l)
{
    free(l->resources);
    free(l->rumours);
    free(l->villages);
    free(l->improvements);
    free(l->units);
    memset(l, 0, sizeof *l);
}

extern "C" int mpx_read_layers(const uint8_t *mpx, uint32_t len, int16_t w, int16_t h, MpxLayers *out)
{
    memset(out, 0, sizeof *out);
    for (auto &s : out->starts)
        s[0] = s[1] = -1;
    OcfReader rd;
    OcfChunk c;
    int err = ocf_read(&rd, mpx, len, "OCMP"), n = 1;
    if (err)
        return err;
    uint32_t cells = (uint32_t)w * (uint32_t)h;
    while (!err && (n = ocf_next(&rd, &c)) == 1) {
        OcfField f;
        ocf_fields(&f, &c);
        if (ocf_is(&c, "HEAD")) {
            if (ocf_get_u16(&f) != (uint16_t)w || ocf_get_u16(&f) != (uint16_t)h)
                err = MPX_E_LAYOUT;
        } else if (ocf_is(&c, "RSRC") || ocf_is(&c, "RUMR") || ocf_is(&c, "IMPR")) {
            uint8_t **to = ocf_is(&c, "RSRC") ? &out->resources
                : ocf_is(&c, "RUMR")          ? &out->rumours
                                              : &out->improvements;
            if (c.version != 1)
                err = OCF_E_NEWER;
            else if (c.len != cells || *to)
                err = MPX_E_LAYOUT;
            else if (!(*to = copy(c.data, cells)))
                err = OCF_E_FULL;
        } else if (ocf_is(&c, "STRT")) {
            uint16_t count = ocf_get_u16(&f);
            if (c.version != 1)
                err = OCF_E_NEWER;
            else if (count > 4)
                err = MPX_E_LAYOUT;
            for (uint16_t i = 0; !err && i < count; i++) {
                out->starts[i][0] = (int16_t)ocf_get_u16(&f);
                out->starts[i][1] = (int16_t)ocf_get_u16(&f);
            }
            out->has_starts = 1;
        } else if (ocf_is(&c, "VILL") && c.version == 2) {
            uint16_t count = ocf_get_u16(&f);
            free(out->villages);
            out->villages = (MpxVillage *)calloc(count ? count : 1, sizeof(MpxVillage));
            if (!out->villages)
                err = OCF_E_FULL;
            for (uint16_t i = 0; !err && i < count; i++) {
                const uint8_t *tc = ocf_get(&f, 2);
                MpxVillage &v = out->villages[i];
                v.x = (int16_t)ocf_get_u16(&f);
                v.y = (int16_t)ocf_get_u16(&f);
                if (!tc || tc[0] > 7)
                    err = MPX_E_LAYOUT;
                else {
                    v.tribe = tc[0];
                    v.capital = tc[1] & 1;
                }
            }
            out->n_villages = count;
            out->has_villages = 1;
        } else if (ocf_is(&c, "VILL") && c.version > 2)
            err = OCF_E_NEWER;
        else if (ocf_is(&c, "UNIT")) {
            const uint8_t *modes = ocf_get(&f, 4);
            uint16_t count = ocf_get_u16(&f);
            if (c.version != 1)
                err = OCF_E_NEWER;
            else if (!modes || out->has_units)
                err = MPX_E_LAYOUT;
            else if (!(out->units = (MpxUnit *)calloc(count ? count : 1, sizeof(MpxUnit))))
                err = OCF_E_FULL;
            for (int i = 0; !err && i < 4; i++)
                out->unit_instead[i] = modes[i] & 1;
            for (uint16_t i = 0; !err && i < count; i++) {
                const uint8_t *b = ocf_get(&f, 4);
                MpxUnit &u = out->units[i];
                u.x = (int16_t)ocf_get_u16(&f);
                u.y = (int16_t)ocf_get_u16(&f);
                if (!b || b[0] > 3 || b[1] > UNIT_SHIP_LAST
                    || (b[2] >= JOB_COUNT && b[2] != MPX_SPEC_AS_CREATED) || u.x < 0 || u.y < 0 || u.x >= w
                    || u.y >= h)
                    err = MPX_E_LAYOUT;
                else {
                    u.nation = b[0];
                    u.type = b[1];
                    u.spec = b[2];
                }
            }
            out->n_units = count;
            out->has_units = 1;
        } else if (ocf_is(&c, "SCEN")) {
            out->year = ocf_get_u16(&f);
            ocf_get_u16(&f);
            if (c.version != 1)
                err = OCF_E_NEWER;
            for (int i = 0; !err && i < 4; i++) {
                const uint8_t *b = ocf_get(&f, 4);
                MpxNation &nt = out->nations[i];
                nt.gold = (int32_t)ocf_get_u32(&f);
                nt.fathers = ocf_get_u32(&f);
                if (!b)
                    err = MPX_E_LAYOUT;
                else {
                    nt.set = b[0] & (MPX_SET_GOLD | MPX_SET_TAX | MPX_SET_FATHERS);
                    nt.tax = b[1];
                }
            }
            out->has_scenario = 1;
        }
        if (!err && f.short_)
            err = MPX_E_LAYOUT;
    }
    if (!err && n < 0)
        err = rd.err;
    if (err)
        mpx_free_layers(out);
    return err;
}
