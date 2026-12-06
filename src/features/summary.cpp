/* summary.cpp -- a European nation's holdings (summary.h): every table walked through api.h's
 * handles, nothing written but the caller's record. */
#include <string>
#include "api.h"
#include "summary.h"

extern "C" int16_t nation_summary(int16_t n, NationSummary *out)
{
    *out = NationSummary{};
    oc::NationRef nation = oc::nation(n);
    if (!nation.valid())
        return 0;
    int largest = -1;
    std::string name;
    for (oc::ColonyRef c : oc::colonies()) {
        if (c.nation() != nation)
            continue;
        out->colonies++;
        out->colonists += (int16_t)c.population();
        out->food += (int16_t)c.stock(GOODS_FOOD);
        if (c.population() > largest) {
            largest = c.population();
            name = c.name();
        }
    }
    for (oc::UnitRef u : oc::units()) {
        if (u.owner() != nation)
            continue;
        out->units++;
        out->ships += u.is_ship();
        out->on_map += u.on_map();
    }
    for (oc::SettlementRef s : oc::settlements())
        out->missions += s.mission_nation() == nation;
    for (int y = 0; y < oc::game().map_height(); y++)
        for (int x = 0; x < oc::game().map_width(); x++)
            out->explored += oc::square(x, y).explored_by(nation);
    out->gold = (int32_t)nation.gold();
    name.copy(out->largest, sizeof out->largest - 1);
    return 1;
}
