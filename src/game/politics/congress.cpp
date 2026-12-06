/* politics/congress.cpp -- liberty bells and the Founding Fathers.
 *
 * From decomp/src/root_0981, decomp/src/ovl06_3b900. */
#include "port.h"
#include "politics/politics.h"
#include "colony/colony.h"
#include "data/data.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "congress_choice.h" /* opencol: a card for each candidate */

int16_t has_father(int16_t nation, int16_t bit)
{
    if (bit < 0)
        return 1;
    if (nation >= 4)
        return 0;
    return g_nations[nation].father_bits[bit >> 3] & (1 << (bit & 7));
}

void set_father(int16_t nation, int16_t father, int16_t on)
{
    uint8_t *p;
    int16_t mask;
    int16_t byte;

    byte = father >> 3;
    mask = 1 << (father & 7);
    p = &g_nations[nation].father_bits[byte];
    if (on)
        *p |= mask;
    else
        *p &= ~mask;
}

int16_t nation_flag_is_clear(int16_t nation, int16_t bit)
{
    if (has_father(nation, bit) != 0)
        return 0;
    return 1;
}

int16_t Century(void)
{
    int16_t n;

    n = 0;
    if (g_game.year >= 1600)
        n++;
    if (g_game.year >= 1700)
        n++;
    return n;
}

int16_t avail_of_father(int16_t nation, int16_t cat)
{
    int16_t n;
    int16_t i;

    n = 0;
    for (i = 0; i < FATHER_COUNT; i++) {
        if (has_father(nation, i) != 0)
            continue;
        if (g_fathers[i].cat != (uint8_t)cat)
            continue;
        if (g_fathers[i].weight[Century()] == 0)
            continue;
        n++;
    }
    return n;
}

int16_t count_fathers_owned(int16_t nation, int16_t cat)
{
    int16_t n;
    int16_t i;

    n = 0;
    for (i = 0; i < FATHER_COUNT; i++) {
        if (has_father(nation, i) == 0)
            continue;
        if (g_fathers[i].cat != (uint8_t)cat)
            continue;
        n++;
    }
    return n;
}

void freedom_name(int16_t nation, char *s)
{

    s[0] = 0;
    say_string(s, g_founding_word[5]);
    space_string(s);
    say_number(s, nation - 24);
}

int16_t best_freedom(int16_t nation)
{
    int16_t bestn2;
    int16_t i5;
    int16_t n;
    int16_t best;

    bestn2 = best = -1;
    if (g_nations[nation].fathers >= 25)
        return 5;
    for (i5 = 0; i5 < 5; i5++) {
        n = avail_of_father(nation, i5);
        if (n >= bestn2) {
            bestn2 = n;
            best = i5;
        }
    }
    return best;
}

static char g_father_seat[FATHER_COUNT] = {0x06, 0x14, 0x01, 0x17, 0x18, 0x16, 0x07, 0x03, 0x08,
                                           0x12, 0x04, 0x15, 0x0a, 0x0d, 0x00, 0x11, 0x05, 0x0c,
                                           0x0f, 0x0b, 0x02, 0x09, 0x0e, 0x13, 0x10};

void draw_congress(int16_t nation)
{
    Portrait *pic;
    DOS_LOCAL(char, name, [0x50]);
    int16_t f;
    int16_t i;

    pic = 0;
    for (i = 0; i < FATHER_COUNT; i++) {
        f = (uint8_t)g_father_seat[i];
        if (has_father(nation, f)) {
            strcpy(name, LIT("CC-"));
            if (f < 10)
                strcat(name, LIT_AT("0", 0x1238));
            say_number(name, f);
            pool_reset();
            pic = (Portrait *)(pool_load(name, 0));
            if (pic)
                draw_icon_scaled(1, (IconSheet__v2 *)(pic), (DosPort *)(&g_screen_port__MapRect), pic->x,
                                 pic->y, 100);
        }
    }
}

void show_fathers(int16_t nation, int16_t f)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, pal, [0x300]);

    g_water_cycling = 0;
    if (pic_load_181f_044e(LIT("CCBKGD"), *(DosPort *)&g_europe_port__MapRect, 0, (void *)pal) == 0) {
        clear_screen();
        set_palette((uint8_t *)((void *)pal));
        port_blit(0, 0, 320, *(DosPort *)&g_europe_port__MapRect, *(DosPort *)&g_screen_port__MapRect, 200);
        if (f >= 0)
            set_father(nation, f, 0);
        draw_congress(nation);
        screen_update(0, 0, 0, 0, 320, 200);
        if (f >= 0) {
            set_father(nation, f, 1);
            draw_congress(nation);
            refresh_map(8);
        }
        wait_for_key();
        clear_screen();
        set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    }
    g_water_cycling = (g_game.game_flags & 0x100) == 0;
    pool_setup();
}

void give_me_liberty(int16_t nation, int16_t father, int16_t unused)
{
    DOS_LOCAL(char, buf, [0x50]);
    int16_t alarm;
    int16_t colony;
    int16_t j5;
    int16_t spec4;
    int16_t i6;
    int16_t save;

    save = g_cur_colony_idx;
    set_europe(nation);
    if (father >= 0) {
        set_father(nation, father, 1);
        popup_say(1, g_fathers[father].name);
        if (g_game.father_owner[father] < 0)
            g_game.father_owner[father] = (char)nation;
    } else {
        freedom_name(nation, buf);
        set_name_slot(1, buf);
    }
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation) && father >= 0) {
        popup_say(0, g_fathers[father].name);
        popup_say(1, get_adjective(nation));
        force_mood(MOOD_INDEPENDENCE);
        ask_text_resource(g_popup_game_txt, LIT("FREEDOM"), 0);
        show_fathers(nation, father);
        pedia_father(father);
        main_screen_redraw();
    }
    g_cur_nation_rec->fathers++;
    g_cur_nation_rec->next_father = -1;
    if (father == FATHER_JAKOB_FUGGER)
        g_cur_nation_rec->boycott = 0;
    if (father == FATHER_LA_SALLE) {
        for (i6 = 0; g_game.colony_count > i6; i6++) {
            set_colony(i6);
            if ((char)g_cur_colony_rec->nation != (char)nation)
                continue;
            if ((int16_t)g_cur_colony_rec->pop < 3)
                continue;
            set_building(BUILDING_STOCKADE, 1);
        }
    }
    if (father == FATHER_JOHN_PAUL_JONES) {
        j5 = create_unit(father == FATHER_JOHN_PAUL_JONES ? 17 : 15, nation, nation - 24, nation - 24);
        if (j5 >= 0) {
            g_units[j5].orders = ORDERS_NONE;
            g_units[j5].dest_x = g_nations[nation].start_x;
            g_units[j5].dest_y = g_nations[nation].start_y;
            g_units[j5].counter = 0;
        }
    }
    if (father == FATHER_POCAHONTAS) {
        for (i6 = 0; i6 < 8; i6++) {
            set_tribe(i6);
            alarm = -g_cur_tribe_rec->anger[nation];
            if (alarm < 0)
                piss_off(i6, nation, alarm, 0);
        }
        for (i6 = 0; g_game.settlement_count > i6; i6++) {
            set_village(i6);
            g_cur_settlement_rec->anger[nation] = 0;
        }
    }
    if (father == FATHER_SIMON_BOLIVAR && nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        g_game.rebel_sentiment += 20;
        g_game.rebel_sentiment = g_game.rebel_sentiment > 100 ? 100 : g_game.rebel_sentiment;
    }
    if (father == FATHER_JEAN_DE_BREBEUF) {
        for (i6 = 0; g_game.settlement_count > i6; i6++) {
            set_village(i6);
            if (g_cur_settlement_rec->mission >= 0
                && (g_cur_settlement_rec->mission & MISSION_NATION_MASK) == nation)
                g_cur_settlement_rec->mission |= MISSION_EXPERT;
        }
    }
    if (father == FATHER_BARTOLOME_DE_LAS_CASAS) {
        for (j5 = 0; g_game.unit_count > j5; j5++) {
            if ((char)unit_nation(j5) != (char)nation)
                continue;
            if (g_units[j5].type == UNIT_COLONISTS && g_units[j5].spec == JOB_CONVERT)
                g_units[j5].spec = JOB_COLONIST_ALT;
        }
        for (i6 = 0; g_game.colony_count > i6; i6++) {
            set_colony(i6);
            if ((char)g_cur_colony_rec->nation != (char)nation)
                continue;
            for (j5 = 0; (int16_t)g_cur_colony_rec->pop > j5; j5++) {
                spec4 = get_specialty(j5);
                if (spec4 == JOB_CONVERT)
                    set_specialty(j5, JOB_COLONIST_ALT);
            }
        }
    }
    if (father == FATHER_FRANCISCO_DE_CORONADO) {
        for (colony = 0; g_game.colony_count > colony; colony++) {
            set_colony(colony);
            coronado_colony(colony, nation);
        }
    }
    if (father == FATHER_WILLIAM_BREWSTER) {
        for (i6 = 0; i6 < 3; i6++) {
            if (g_nations[nation].recruit[i6] == 25 || g_nations[nation].recruit[i6] == 26)
                g_nations[nation].recruit[i6] = 28;
        }
    }
    set_colony(save);
    DrawMap(1);
}

void choose_freedom(int16_t nation)
{
    int16_t ev5;
    int16_t chosen;
    int16_t rank;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t avail;
    DosPopup__v1 *popup;
    int16_t i;
    int16_t best;
    int16_t total;
    int16_t roll;
    DOS_LOCAL(int16_t, cand, [FATHER_CAT_COUNT]);
    DOS_LOCAL(int16_t, j, );

    popup = 0;
    set_europe(nation);
    rank = Century();
    avail = 0;
    for (i = 0; i < FATHER_CAT_COUNT; i++) {
        cand[i] = -1;
        total = 0;
        if (avail_of_father(nation, i) != 0) {
            avail++;
            for (j = 0; j < FATHER_COUNT; j++) {
                if (has_father(nation, j))
                    continue;
                if (g_fathers[j].cat != (uint8_t)i)
                    continue;
                total += g_fathers[j].weight[rank];
            }
            roll = rand_range(1, total);
            best = -1;
            for (j = 0; best < 0 && j < FATHER_COUNT; j++) {
                if (has_father(nation, j))
                    continue;
                if (g_fathers[j].cat != (uint8_t)i)
                    continue;
                roll -= g_fathers[j].weight[rank];
                if (roll <= 0)
                    best = j;
            }
            cand[i] = best;
        }
    }
    chosen = best_freedom(nation);
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        if (avail == 0)
            return;
        force_mood(MOOD_INDEPENDENCE);
        for (;;) {
            if (congress_details_shown()) { /* opencol: a card each, the same question and answer */
                g_popup_help = 1;
                ev5 = DECIDE(Ask(Q_NEXT_FATHER).nation(nation), congress_choose(nation_num(nation), cand));
            } else {
                popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("WHICHFREEDOM"), 0));
                if (popup == 0)
                    return;
                popup->list_rows = 8;
                if (avail != 0) {
                    for (i = 0; i < FATHER_CAT_COUNT; i++) {
                        if (avail_of_father(nation, i) == 0)
                            continue;
                        buf[0] = 0;
                        say_string(buf, g_fathers[cand[i]].name);
                        space_string(buf);
                        open_string(buf);
                        say_string(buf, g_founding_word[i]);
                        space_string(buf);
                        say_string(buf, g_misc_words[MISC_ADVISOR]);
                        close_string(buf);
                        Popup_item((DosPopup *)(popup), buf, i + 1);
                    }
                }
                g_popup_help = 1;
                ev5 = DECIDE(Ask(Q_NEXT_FATHER).nation(nation), POPUP_EXEC((DosPopup *)(popup)));
                POPUP_DTOR(popup);
                popup = 0;
            }
            if (ev5 <= 0)
                continue;
            chosen = ev5 - 1;
            if (g_dialog_help_used) {
                pedia_father(cand[chosen]);
                main_screen_redraw();
                continue;
            }
            break;
        }
    }
    g_cur_nation_rec->next_father = cand[chosen];
}

int16_t freedom_level(int16_t nation)
{
    int16_t v;
    int16_t r;

    v = (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) ? g_game.difficulty * 2 + 6
                                                                    : (14 - g_game.difficulty);
    v = v << 3;
    if (g_game.year >= 1600)
        v += v >> 1;
    if (g_game.year >= 1650)
        v += v >> 1;
    if (g_game.year >= 1700)
        v += v >> 1;
    if (g_game.year >= 1750)
        v += v >> 1;
    r = (g_nations[nation].fathers + 1) * v + 1;
    if (g_nations[nation].fathers == 0)
        r = r >> 1;
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        r = g_game.difficulty * 1500 + 2000;
    return r;
}

void add_liberty(int16_t nation, int16_t bells)
{
    set_europe(nation);
    g_cur_nation_rec->bells += bells;
    g_cur_nation_rec->bells_total += bells;
    if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_cur_nation_rec->next_father < 0)
        choose_freedom(nation);
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        && !(g_game.game_flags & (GAMEFLAG_INTERVENTION | GAMEFLAG_ADVICE_GIVEN))
        && g_cur_nation_rec->bells > bells) {
        popup_country(0, 1, g_game.intervention_nation);
        set_text_arg_l(0, (int32_t)freedom_level(nation));
        popm(LIT("AMBUSHHINT"), DUDE_MILITARY);
        popm(LIT("CONSIDER"), DUDE_MILITARY);
        g_game.game_flags |= GAMEFLAG_ADVICE_GIVEN;
    }
    if (freedom_level(nation) <= g_cur_nation_rec->bells) {
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
            if (!(g_game.game_flags & GAMEFLAG_INTERVENTION)) {
                intervention();
                g_cur_nation_rec->bells = 0;
            }
        } else {
            /* opencol: the bells past the father's cost, at most this turn's, wait for the next
             * (hammers-and-bells-carry-over, rules.h); freedom_level before he joins and counts */
            int16_t left = 0;
            if (rule(RULE_HAMMERS_AND_BELLS_CARRY_OVER) && g_cur_nation_rec->next_father >= 0)
                left = max(min((int16_t)(g_cur_nation_rec->bells - freedom_level(nation)), bells), 0);
            if (g_cur_nation_rec->next_father >= 0)
                give_me_liberty(nation, g_cur_nation_rec->next_father, 0);
            g_cur_nation_rec->bells = left;
        }
    }
}
