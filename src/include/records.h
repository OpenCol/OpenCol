/* records.h -- the game's records; edited by hand (first imported from decomp/include/records.h
 * and the records the module files declared).
 *
 * The game's records in their 1994 layout: fixed-width 16-bit types, packed to 2 bytes as
 * Microsoft C /Zp2 packs them, stored pointers as far_ptr, near_ptr and code_ptr (mem.h). */
#ifndef PORT_RECORDS_H
#define PORT_RECORDS_H
#include <stdint.h>
#include "mem.h"
#pragma pack(push, 2)
typedef struct POINT {
    int16_t x, y;
} POINT;
typedef struct RECT {
    int16_t left, top, right, bottom;
} RECT;
typedef void (*TimerFn)(int16_t slot, int16_t count);
typedef uint16_t (*FFIO)(void *buf, uint16_t *n);
typedef int16_t (*FFPACK)(FFIO rd, FFIO wr, void *work, int16_t *type, uint16_t *dsize);
typedef int16_t (*FFUNPACK)(FFIO rd, FFIO wr, void *work);
typedef int16_t (*FFUNPACK_TO)(FFIO rd, void *dst, void *work);
typedef int16_t (*FFUNPACK_MEM)(void *src, void *dst, void *work);
typedef struct AnimEvent AnimEvent;
typedef struct Audio Audio;
typedef struct BackdropWin BackdropWin;
typedef struct Bmhd Bmhd;
typedef struct BuildNeed BuildNeed;
typedef struct BuildingRec BuildingRec;
typedef struct ButtonSlot ButtonSlot;
typedef struct Colony Colony;
typedef struct CreditCue CreditCue;
typedef struct CtrlBlock CtrlBlock;
typedef struct FameEntry FameEntry;
typedef struct Father Father;
typedef struct FlicFrame FlicFrame;
typedef struct FontFile FontFile;
typedef struct FontRec FontRec;
typedef struct GameBrains GameBrains;
typedef struct GameState GameState;
typedef struct GoodsRec GoodsRec;
typedef struct GoodsRow GoodsRow;
typedef struct GrafRec GrafRec;
typedef struct Handle Handle;
typedef struct ImgDesc ImgDesc;
typedef struct LeaderFace LeaderFace;
typedef struct LevelRec LevelRec;
typedef struct ListItem ListItem;
typedef struct ListIter ListIter;
typedef struct ListWin ListWin;
typedef struct ListboxHandlers ListboxHandlers;
typedef struct MSFile MSFile;
typedef struct MSWin MSWin;
typedef struct MapRect MapRect;
typedef struct MapSize MapSize;
typedef struct Mci Mci;
typedef struct MciDev MciDev;
typedef struct MemBlock MemBlock;
typedef struct MenuItem MenuItem;
typedef struct MonsterSlot MonsterSlot;
typedef struct Nation Nation;
typedef struct NationText NationText;
typedef struct Palette Palette;
typedef struct PediaEntry PediaEntry;
typedef struct Pickup Pickup;
typedef struct PlacementRec PlacementRec;
typedef struct Plan Plan;
typedef struct Point Point;
typedef struct PopupEdit PopupEdit;
typedef struct PopupItem PopupItem;
typedef struct PopupLine PopupLine;
typedef struct Port Port;
typedef struct Pos Pos;
typedef struct RGBTreeNode RGBTreeNode;
typedef struct RadioItem RadioItem;
typedef struct Recruit Recruit;
typedef struct Resource Resource;
typedef struct Stop Stop;
typedef struct RouteRec RouteRec;
typedef struct ScaleSlot ScaleSlot;
typedef struct Settlement Settlement;
typedef struct SpecRec SpecRec;
typedef struct TerrainRec TerrainRec;
typedef struct Tribe Tribe;
typedef struct TribeName TribeName;
typedef struct Unit Unit;
typedef struct UnitType UnitType;
typedef struct WinGRec WinGRec;
typedef struct Wing Wing;
typedef struct DosPort DosPort;
typedef struct DosFont DosFont;
typedef struct IconEntry IconEntry;
typedef struct IconSheet IconSheet;
typedef struct PopupHdr PopupHdr;
typedef struct DosPopup DosPopup;
typedef struct DosGoods DosGoods;
typedef struct DosAnim DosAnim;
typedef struct Portrait Portrait;
typedef struct DosSprite DosSprite;
typedef struct MenuStyle MenuStyle;
typedef struct MenuSub MenuSub;
typedef struct Menu Menu;
typedef struct MapView MapView;
typedef struct TextStyle TextStyle;
typedef struct DosItem DosItem;
typedef struct DosLine DosLine;
typedef struct DosEdit DosEdit;
typedef struct DosAttach DosAttach;
typedef struct MenuItemHead MenuItemHead;
typedef struct ClassRec ClassRec;
typedef struct DosLeaderFace DosLeaderFace;
typedef struct FFEntry FFEntry;
typedef struct FileIO FileIO;
typedef struct SheetHeader SheetHeader;
typedef struct SheetEntry SheetEntry;
typedef struct SheetSprite SheetSprite;
typedef struct Sheet Sheet;
typedef struct Rect4 Rect4;
typedef struct Arena Arena;
typedef struct IconRec IconRec;
typedef struct CycleRange CycleRange;
typedef struct ColorCycle ColorCycle;
typedef struct Colours Colours;
typedef struct SndRec SndRec;
typedef struct DosPopup__v1 DosPopup__v1;
typedef struct DosSprite__v1 DosSprite__v1;
typedef struct DosFont__v1 DosFont__v1;
typedef struct FileIO__v1 FileIO__v1;
typedef struct IconRec__v1 IconRec__v1;
typedef struct IconSheet__v1 IconSheet__v1;
typedef struct IconRec__v2 IconRec__v2;
typedef struct IconSheet__v2 IconSheet__v2;
struct AnimEvent {
    int16_t time;
    int16_t count;
    int16_t kind;
};
struct Audio {
    char pad[0x8c];
    far_ptr<void> mci;
    code_ptr<void(void)> on_mci_done;
};
struct BackdropWin {
    char pad[0xc4];
    int16_t shown_half;
};
struct Bmhd {
    uint16_t w, h;
    int16_t x, y;
    uint8_t nplanes;
    int8_t masking;
    uint8_t compression;
    char pad;
    int16_t transparent;
    char xasp, yasp;
    int16_t pagew, pageh;
};
struct BuildNeed {
    uint8_t building, expert_job, goods, f3;
};
struct BuildingRec {
    int16_t name;
    int8_t prereq2;
    int8_t prev_level;
    int8_t next_level;
    int8_t kind;
    int8_t family;
    int8_t tools;
    int8_t min_pop;
    int8_t upkeep;
    int16_t hammers;
};
struct ButtonSlot {
    int16_t cmd;
    int16_t x;
};
struct Colony {
    uint8_t x, y;
    char name[24];
    uint8_t nation;
    uint8_t ai_flags;
    uint8_t status;
    uint8_t ai_plan_flags;
    uint8_t want_defenders_threat;
    int8_t pop;
    uint8_t jobs[32];
    uint8_t spec[32];
    uint8_t teach_progress[16];
    int8_t slots[20];
    int8_t flags[6];
    int8_t flags2[2];
    int8_t ai_idle_turns;
    int8_t wanted_goods;
    int8_t want_defenders;
    int8_t turns_since_ship;
    int16_t changed;
    int16_t hammers;
    int8_t item;
    uint8_t warehouses;
    uint8_t capitols;
    uint8_t mine;
    int16_t bonus_hammers;
    int16_t stock[16];
    uint8_t hist_pop[4];
    uint8_t hist_bld[4];
    int32_t bells;
    int32_t bells_cap;
};
struct CreditCue {
    int16_t start, end;
};
struct CtrlBlock {
    uint16_t handle;
    far_ptr<void> ctl;
    int16_t shared_bitmaps;
    uint16_t bmp0, bmp1, bmp2;
    int16_t hot, pressed, f12;
    far_ptr<void> data;
    int16_t f18, f1a, kind;
};
struct FameEntry {
    char name[0x18];
    int16_t nation, indep, granted, year, season, difficulty, raw_score, rating, rank;
};
struct Father {
    int16_t name;
    uint8_t cat;
    uint8_t weight[3];
};
struct FlicFrame {
    int32_t size;
    int16_t type;
    int16_t chunks;
    char reserved[8];
};
struct FontFile {
    char pad[0x100];
    int16_t count;
};
struct FontRec {
    uint16_t hfont;
    int16_t owned;
};
struct GameBrains {
    int16_t f0;
    int16_t step;
    int16_t phase;
    int16_t awaiting_human;
    int16_t nation;
    int16_t unit_held;
};
struct GameState {
    int16_t tutorial_flags, game_flags, colony_options, hint_flags, america_map, year, season, turn_counter,
        view_mode, selected_unit, turn_nation, view_nation, player_nation, settlement_count, unit_count,
        colony_count, trade_route_count, reveal_all, view_override;
    uint8_t difficulty;
    int8_t year_hi, year_lo;
    int8_t father_owner[25];
    int16_t game_in_progress, human_turn_active, end_of_turn_pending;
    int16_t war_started[4];
    int16_t rebel_sentiment, mother_country_idx, intervention_nation, merc_nation, rebel_step;
    int16_t royal_forces[4];
    int16_t force[4];
    int16_t base_sales[16];
    uint8_t woodcuts_seen[4];
};
struct GoodsRec {
    int8_t start_lo, start_hi, price_min, price_max, spread, up, down, drift;
    uint8_t shift;
    char f9;
};
struct GoodsRow {
    uint16_t kind[9];
    int16_t count[9];
    int16_t part[9];
};
struct GrafRec {
    uint16_t handle;
    uint16_t hdc;
    int16_t hobj;
    uint16_t hbm;
    uint16_t old;
    int16_t topdown;
    int16_t w;
    int16_t h;
    int16_t stride;
};
struct Handle {
    uint16_t handle;
};
struct ImgDesc {
    int16_t left, top, w, h;
    uint8_t flags;
};
struct LeaderFace {
    uint8_t a, b, c, pad;
};
struct LevelRec {
    int16_t name, settlement, settlements;
};
struct ListItem {
    int16_t hwnd;
    char rest[0x90];
};
struct ListIter {
    char pad[4];
    far_ptr<int32_t> head;
    far_ptr<int32_t> cur;
};
struct ListWin {
    char pad[0x26];
    int16_t count;
    char pad2[6];
    far_ptr<ListItem> items;
};
struct ListboxHandlers {
    char pad0[2];
    int16_t id;
    char pad[0x1c - 4];
    code_ptr<void(int16_t id)> handler;
};
struct MSFile {
    int16_t writable;
    int16_t handle;
    char ofs[0x88];
};
struct MSWin {
    uint16_t handle;
    uint16_t hwnd;
    uint16_t hdc;
    int16_t focus;
    uint16_t hbrush;
    uint16_t hpal;
    uint16_t hcursor;
    far_ptr<void> pattern;
    int32_t f12;
    far_ptr<void> icon;
    int16_t drag_by_client;
    int16_t size_by_edges;
    int16_t drag_height;
    int16_t edge_width;
    int16_t destroyed;
    uint16_t flags;
};
struct MapRect {
    int16_t left, top, right, bottom;
};
struct MapSize {
    int16_t w, h;
};
struct Mci {
    char pad0[4];
    uint16_t devid;
    char pad6[8 - 6];
    uint32_t parm;
};
struct MciDev {
    char pad[4];
    uint16_t id;
};
struct MemBlock {
    uint8_t kind;
    char owns_handle;
    int16_t handle;
    far_ptr<void> ptr;
    uint16_t used;
    uint16_t size;
    uint16_t avail;
};
struct MenuItem {
    union {
        struct {
            int16_t flags;
            int16_t hotkey;
            int16_t id;
            far_ptr<char> text;
            int16_t fa;
            int16_t fc;
            far_ptr<struct MenuItem> next;
            far_ptr<struct MenuItem> prev;
        };
        struct {
            uint16_t hwnd;
        };
        struct {
            char at_0x2[0x2];
            RECT rect;
        };
        struct {
            char at_0xa[0xa];
            int16_t index;
        };
        struct {
            char at_0xc[0xc];
            int16_t style;
        };
    };
};
struct MonsterSlot {
    char active;
    char pad;
    int16_t frame;
    int16_t count;
};
struct Nation {
    uint8_t flags;
    int8_t tax;
    uint8_t recruit[3];
    uint8_t grants_taken;
    uint8_t recruit_count;
    uint8_t father_bits[4];
    char pad_0b[1];
    int16_t bells;
    int16_t bells_total;
    int16_t last_tax_delta;
    int16_t next_father;
    uint8_t fathers;
    char pad_15[1];
    int16_t f16;
    uint8_t villages_burned;
    uint8_t support;
    uint8_t shown;
    uint8_t f1b[2];
    char pad_1d[1];
    int16_t artillery;
    int16_t boycott;
    int32_t royal_gold;
    int32_t net_take;
    int32_t gold;
    int16_t crosses;
    int16_t need;
    uint8_t start_x;
    uint8_t start_y;
    uint8_t rel[12]; /* the four Europeans, then the eight tribes */
    uint8_t timer[4];
    uint8_t seed;
    uint8_t seed_add;
    int16_t founded;
    uint8_t artillery_credit;
    uint8_t muskets;
    uint16_t horses;
    int8_t price[16];
    int16_t drift[16];
    int32_t trade_gold[16];
    int32_t trade_tons[16];
    int32_t sold[16];
};
struct NationText {
    char leader[24];
    char country[24];
    uint8_t once_flags;
    int8_t control;
    int16_t colony_names_used;
};
struct Palette {
    int16_t version;
    int16_t count;
    struct {
        uint8_t r, g, b, reserved;
    } e[256];
    uint16_t hpal;
};
struct PediaEntry {
    int16_t name, category, index;
};
struct Pickup {
    int16_t colony;
    int16_t value;
    int8_t loads;
    uint8_t troops;
};
struct PlacementRec {
    int16_t id;
    RECT rect;
    int16_t state;
};
struct Plan {
    int8_t x, y, kind, priority;
};
struct Point {
    int16_t x, y;
};
struct PopupEdit {
    int16_t f0;
    int16_t width;
    int16_t maxlen;
    int16_t index;
    far_ptr<char> label;
    far_ptr<char> buf;
    far_ptr<struct PopupEdit> next;
};
struct PopupItem {
    int16_t flags;
    int16_t id;
    int16_t index;
    far_ptr<char> text;
    far_ptr<struct PopupItem> next;
    far_ptr<struct PopupItem> prev;
};
struct PopupLine {
    int16_t flags;
    far_ptr<char> text;
    far_ptr<struct PopupLine> next;
};
struct Port {
    int16_t f0;
    int16_t width;
    int16_t height;
    int16_t stride;
    char pad[0x18 - 8];
    far_ptr<uint8_t> bits;
};
struct Pos {
    int16_t x, y;
};
struct RGBTreeNode {
    uint8_t flags[3];
    uint8_t pad;
    int16_t v;
    int16_t lo;
    int16_t hi;
};
struct RadioItem {
    uint16_t hwnd;
    RECT rc;
    int16_t index;
    int16_t enabled;
    char label[0x80];
    char key;
    char pad_8f;
    int16_t accel;
};
struct Recruit {
    char f0;
    uint8_t type;
    char tax_cut, f3;
    int16_t price;
};
struct Resource {
    int16_t f0;
    int16_t handle;
    far_ptr<void> data;
};
struct Stop {
    int16_t colony;
    char rest[8];
};
struct RouteRec {
    char name[32];
    uint8_t sea;
    uint8_t count;
    Stop stops[4];
};
struct ScaleSlot {
    int16_t num, den;
    int32_t stamp;
    int16_t map[0x400];
};
struct Settlement {
    union {
        struct {
            uint8_t x;
            uint8_t y;
            uint8_t owner;
            uint8_t flags;
            uint8_t size;
            int8_t mission;
            int8_t growth;
            int8_t refused;
            int8_t sold;
            int8_t bought;
            int16_t anger[4];
        };
        struct {
            char x0[2];
        };
    };
};
struct SpecRec {
    int16_t name;
    int16_t expert;
    int16_t school;
    int16_t price;
};
struct TerrainRec {
    uint16_t name;
    uint8_t movement;
    uint8_t defence;
    uint8_t work_turns;
    uint8_t value;
    char best_goods_value;
    uint8_t
        yield[9]; /* one per outdoor job, JOB_FARMER .. JOB_FISHERMAN: 0..7 are also the goods they make */
};
struct Tribe {
    union {
        struct {
            uint8_t x, y;
            uint8_t level;
            uint8_t flags;
            uint8_t f4;
            uint8_t count;
            uint8_t f6;
            int8_t muskets;
            int8_t horse_herds;
            char f9;
            int16_t horses;
            int16_t silver_base;
            int16_t goods_drift[16];
            int16_t mood[4];
            int8_t calm[4];
            uint8_t b3a[12];
            int16_t anger[4];
        };
        struct {
            char x0[2];
        };
    };
};
struct TribeName {
    int16_t name, adjective, treasure;
};
struct Unit {
    uint8_t x, y, type, flags, flags2, moves_used;
    int8_t home;
    int8_t mission;
    uint8_t orders, dest_x, dest_y;
    int8_t last_dir;
    uint8_t cargo_count;
    uint8_t cargo[3];
    union {
        uint8_t amount[6];
        struct {
            uint8_t unused, work_turns;
            int8_t work_dir;
            uint8_t unused13, trade_loaded, tools;
        } w;
        struct {
            uint8_t unused10[2];
            int16_t turn_stamp;
        } n;
    } hold;
    uint8_t counter;
    char spec;
    int16_t link, link2;
};
struct UnitType {
    int16_t name;
    uint8_t icon, b3, moves, defence, attack, holds, size, hammers, tools, guns, hull, bits;
};
struct WinGRec {
    uint16_t handle;
    uint16_t hdc;
    uint16_t hpal;
    uint16_t hbitmap;
    uint16_t oldbm;
};
struct Wing {
    char pad0[0xe];
    int16_t height;
    int16_t rowbytes;
};
struct DosPort {
    union {
        struct {
            int16_t h;
            int16_t w;
            far_ptr<char> bits;
        };
        struct {
            char at_0x4[0x4];
            uint16_t off;
        };
        struct {
            char at_0x6[0x6];
            uint16_t seg;
        };
    };
};
struct DosFont {
    uint8_t height;
};
struct IconEntry {
    int16_t x0, y0, f4, f6, w, h;
};
struct IconRec {
    union {
        struct {
            int16_t x;
            int16_t w;
            int16_t h;
            char rest[6];
        };
        struct {
            char at_0x4[0x4];
            int16_t x0;
        };
        struct {
            char at_0x6[0x6];
            int16_t y0;
        };
    };
};
struct IconSheet {
    union {
        struct {
            char hdr[0x36];
            IconEntry icon[1];
        };
        struct {
            char at_0x3e[0x3e];
            IconRec rec[1];
        };
    };
};
struct PopupHdr {
    int16_t result;
    int16_t n_items;
    char pad4[6];
    int16_t flags;
    char padc[0x3a];
    int16_t row_gap;
    int16_t margin;
    int16_t f4a;
};
struct TextStyle {
    int16_t spacing;
    int16_t color;
    int16_t hi_color;
    int16_t alt_color;
    int16_t shadow;
    int16_t ca;
    far_ptr<DosFont> font;
};
struct DosPopup {
    int16_t result;
    int16_t n_items;
    int16_t n_lines;
    int16_t n_sprites;
    int16_t n_edits;
    int16_t flags;
    int16_t pos_x;
    int16_t pos_y;
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
    int16_t r_x;
    int16_t r_y;
    int16_t r_w;
    int16_t r_h;
    int16_t item_w;
    int16_t list_rows;
    int16_t items_x;
    int16_t items_y;
    int16_t width;
    int16_t text_x;
    int16_t text_y;
    int16_t spr_h;
    int16_t spr_lw;
    int16_t f32;
    int16_t edit_w;
    int16_t f36;
    int16_t f38;
    int16_t f3a;
    int16_t col0;
    int16_t col1;
    int16_t col2;
    int16_t col3;
    int16_t col4;
    int16_t row_gap;
    int16_t margin;
    int16_t f4a;
    far_ptr<DosItem> sel_item;
    far_ptr<DosSprite> first_sprite;
    far_ptr<DosItem> items;
    far_ptr<DosLine> lines;
    far_ptr<DosSprite> sprites;
    far_ptr<DosEdit> edits;
    far_ptr<DosAttach> attach;
    far_ptr<DosSprite> dude;
    far_ptr<char> dude_name;
    far_ptr<void> last_item;
    TextStyle style;
    char arena[0x12];
};
struct DosGoods {
    int8_t start_lo, start_hi, price_min, price_max, spread, up, down, drift;
    uint8_t shift;
};
struct DosAnim {
    union {
        struct {
            char pad0[0x10];
            int16_t f10;
            int16_t f12;
            int16_t f14;
            char pad16[0x34];
            int16_t w;
            int16_t h;
        };
        struct {
            char at_0x46[0x46];
            int16_t x;
        };
        struct {
            char at_0x48[0x48];
            int16_t y;
        };
    };
};
struct Portrait {
    char pad[0x46];
    int16_t x;
    int16_t y;
};
struct DosSprite {
    int16_t x;
    int16_t x2;
    int16_t idx;
    int16_t key;
    far_ptr<char> label;
    far_ptr<IconSheet> sheet;
    far_ptr<struct DosSprite> next;
};
struct MenuStyle {
    int16_t spacing;
    int16_t color;
    int16_t hi;
    int16_t alt;
    far_ptr<DosFont> font;
};
struct MenuSub {
    int16_t n_items;
    int16_t x;
    int16_t w;
    int16_t drop_w;
    int16_t hotkey;
    int16_t id;
    int16_t flags;
    far_ptr<char> name;
    far_ptr<struct Menu> menu;
    far_ptr<struct MenuSub> next;
    far_ptr<struct MenuSub> prev;
    far_ptr<MenuItem> items;
};
struct Menu {
    int16_t chosen;
    int16_t n_subs;
    int16_t bar_h;
    int16_t title_gap;
    int16_t item_gap;
    int16_t gap;
    int16_t item_pad;
    int16_t bar_col;
    int16_t bar_col2;
    int16_t drop_col;
    int16_t drop_col2;
    int16_t sel_col;
    int16_t sel_col2;
    int16_t title_col;
    int16_t title_col2;
    int16_t frame_col;
    MenuStyle bar;
    MenuStyle drop;
    far_ptr<MenuSub> subs;
    char arena[0x12];
};
struct MapView {
    int16_t x, y, zoom;
};
struct DosItem {
    int16_t flags;
    int16_t hotkey;
    int16_t key;
    int16_t value;
    far_ptr<char> text;
    int16_t fc;
    int16_t fe;
    far_ptr<struct DosItem> next;
    far_ptr<struct DosItem> prev;
};
struct DosLine {
    int16_t flags;
    far_ptr<char> text;
    far_ptr<struct DosLine> next;
};
struct DosEdit {
    int16_t flags;
    int16_t label_w;
    int16_t field_w;
    int16_t len;
    far_ptr<char> label;
    far_ptr<char> buf;
    far_ptr<struct DosEdit> next;
};
struct DosAttach {
    int16_t f0;
    int16_t f2;
    int16_t b;
    int16_t f6;
    int16_t f8;
    int16_t fa;
    far_ptr<void> a;
};
struct MenuItemHead {
    int16_t id;
    int16_t kind;
};
struct ClassRec {
    int16_t name;
    int16_t transport_cost;
};
struct DosLeaderFace {
    uint8_t a, b, c;
};
struct FFEntry {
    union {
        struct {
            char type;
            char flag;
            int32_t size;
            int32_t packed;
        };
        struct {
            char at_0x6[0x6];
            int32_t offset;
        };
    };
};
struct FileIO {
    union {
        struct {
            int16_t open;
            int16_t reading;
            char kind;
            char pad5;
            near_ptr<FILE> fp;
            int16_t x8;
            int16_t xa;
            int32_t xc;
            int32_t x10;
            int32_t size;
            int16_t next;
            char magic[12];
            int16_t x26;
            int16_t count;
            FFEntry ent[16];
        };
        struct {
            char at_0x14[0x14];
            int32_t total;
        };
        struct {
            char at_0x18[0x18];
            int16_t x18;
        };
        struct {
            char at_0x30[0x30];
            char rest[0x9a];
        };
    };
};
struct SheetHeader {
    char packed;
    char pad1;
    int16_t x2;
    int16_t x4;
    int16_t x6[16];
    int16_t count;
    char x28[0x68];
    int16_t x90;
    int16_t x92;
    int32_t data_size;
    char x98[0x10];
};
struct SheetEntry {
    int16_t x0;
    int16_t x2;
    int16_t size;
    int16_t x6;
    int16_t x8;
    int16_t xa;
    int16_t w;
    int16_t h;
};
struct SheetSprite {
    far_ptr<char> bits;
    int16_t x4;
    int16_t x6;
    int16_t w;
    int16_t h;
};
struct Sheet {
    int16_t x0;
    int16_t x2;
    int16_t count;
    int16_t x6;
    int16_t x8[16];
    int16_t x28;
    int16_t x2a;
    char packed;
    char pad2d;
    int32_t x2e;
    int32_t x32;
    int32_t x36;
    int32_t x3a;
    int32_t x3e;
    SheetSprite spr[1];
};
struct Rect4 {
    int16_t h;
    int16_t w;
    int16_t y;
    int16_t x;
};
struct Arena {
    char kind;
    char owned;
    far_ptr<char> base;
    far_ptr<char> next;
    int32_t size;
    int32_t left;
};
struct CycleRange {
    uint8_t count, pos, start, speed;
};
struct ColorCycle {
    int16_t n;
    CycleRange r[8];
};
struct Colours {
    uint8_t c[4];
};
struct SndRec {
    uint8_t key;
    char f1[5];
    char val;
    char f7;
};
struct DosPopup__v1 {
    int16_t result;
    int16_t n_items;
    char pad4[6];
    uint8_t flags;
    char padb[0x17];
    int16_t list_rows;
};
struct DosSprite__v1 {
    char pad[0x4a];
    int16_t w;
};
struct DosFont__v1 {
    char height;
};
struct FileIO__v1 {
    int16_t open;
    char pad[0x2a];
    int32_t size;
    char rest[0x9a];
};
struct IconRec__v1 {
    int16_t w;
    int16_t h;
    char rest[8];
};
struct IconSheet__v1 {
    char head[0x3e];
    IconRec__v1 rec[1];
};
struct IconRec__v2 {
    far_ptr<uint8_t> data;
    int16_t x0;
    int16_t y0;
    int16_t w;
    int16_t h;
};
struct IconSheet__v2 {
    char hdr[0x36];
    IconRec__v2 icon[1];
};
#pragma pack(pop)
static_assert(sizeof(Colony) == 0xca, "Colony is 0xca bytes in the original");
static_assert(sizeof(GameState) == 0x8e, "GameState is 0x8e bytes in the original");
static_assert(sizeof(MapSize) == 0x4, "MapSize is 0x4 bytes in the original");
static_assert(sizeof(Nation) == 0x13c, "Nation is 0x13c bytes in the original");
static_assert(sizeof(NationText) == 0x34, "NationText is 0x34 bytes in the original");
static_assert(sizeof(Settlement) == 0x12, "Settlement is 0x12 bytes in the original");
static_assert(sizeof(Tribe) == 0x4e, "Tribe is 0x4e bytes in the original");
static_assert(sizeof(Unit) == 0x1c, "Unit is 0x1c bytes in the original");
static_assert(sizeof(TerrainRec) == 0x10, "TerrainRec is 0x10 bytes in the original");
#endif
