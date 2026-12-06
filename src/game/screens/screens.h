/* screens/screens.h -- the full-screen reports, Colonopedia, woodcuts.
 *
 * The functions src/game/screens/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_SCREENS_H
#define GAME_SCREENS_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* screens/colonopedia.cpp */
void pedia_list_free(void);
int16_t pedia_list_alloc(void);
void pedia_list_add(int16_t word, int16_t cat, int16_t idx);
void pedia_list_swap(int16_t a, int16_t b);
void pedia_list_sort(void);
void pedia_cell_pos(int16_t n, int16_t *x, int16_t *y);
int16_t pedia_cell_hit(void);
void pedia_entry_name(int16_t n, char *buf);
void pedia_heading(char *buf, int16_t n);
void pedia_text(char *key);
void pedia_backdrop(void);
void pedia_cargo_line(int16_t goods, int16_t spec, int16_t y);
void pedia_goods(int16_t goods);
void pedia_unit(int16_t type);
void pedia_terrain(int16_t terr);
void pedia_show(int16_t job);
void pedia_building(int16_t idx);
void pedia_father(int16_t n);
void pedia_misc(int16_t n);
void pedia_list_draw(int16_t sel, int16_t update);
void pedia_list_fill(int16_t kind);
void pedia_menu(int16_t kind);

/* screens/reports.cpp */
void report_load_picture(int16_t n);
void report_ok_button(int16_t x, int16_t y);
void reports_indian(int16_t nation);
void reports_religious(int16_t nation);
void reports_continental(int16_t nation);
void extended_labor_report(int16_t nation, int16_t spec, int16_t count);
void reports_labor(int16_t nation);
void econ_report3(int16_t nation);
void econ_report2(int16_t nation);
void reports_econ(int16_t nation);
void colony_report_top(void);
void colony_liberty_report(int16_t nation);
void colony_military_top(void);
void colony_military_report(int16_t nation);
void ship_report_top(int16_t nation);
void reports_ship(int16_t nation);
void reports_foreign(int16_t nation);
/* opencol: a report's page (0 the first), drawn as the original draws it, the game's state given
 * back (a pure draw, draw_check.h): 1, or 0 when it has no such page. The reports by the number
 * of their picture (REPORTn): the economic report's European trade is followed by its pages of
 * colonies' cargo, and the colonies' military garrisons by their Sons of Liberty. */
enum {
    REPORT_INDIAN = 1,
    REPORT_RELIGIOUS,
    REPORT_CONTINENTAL,
    REPORT_LABOR,
    REPORT_ECONOMIC,
    REPORT_COLONY,
    REPORT_NAVAL,
    REPORT_FOREIGN
};
int16_t reports_draw(int16_t report, int16_t nation, int16_t page);
/* the labor report's page for one specialty (as a click on it opens), the same way */
int16_t labor_detail_draw(int16_t nation, int16_t spec);

/* screens/score.cpp */
void wood_panel(void);
void pop_guy(int16_t pic);
int16_t score_report(int16_t draw);
int16_t Fame(int16_t show, int16_t *rank_out);
void HallOfFame(FameEntry *entry);
void FinalScore(void);

/* screens/woodcuts.cpp */
void woodcut_set(int16_t n, int16_t on);
int16_t woodcut_get(int16_t n);
int16_t woodcut(int16_t hint);
void blank_screen(void);
void woodcut_draw_sheet(IconSheet *s);
int16_t woodcut_show(int16_t n);
}
// clang-format on
#endif
