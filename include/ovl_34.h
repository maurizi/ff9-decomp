#ifndef OVL_34_H
#define OVL_34_H

/* Declarations local to overlay 0x34 (config menu, loaded at 0x801EDF00).
 * Overlay addresses mean different things in different overlays, so they
 * live here, not in ff9.h. */
#include "ff9.h"

/* config rows (list index), in the order of their titles (text 24-36) and s_menuConfigRowText */
enum {
    CONFIG_ROW_SOUND,         /* Stereo / Mono */
    CONFIG_ROW_CONTROLLER,    /* Normal / Custom (button mapping window) */
    CONFIG_ROW_CURSOR,        /* Initial / Memory */
    CONFIG_ROW_ATB,           /* Active / Wait */
    CONFIG_ROW_CAMERA,        /* Battle Camera: Auto / Fixed */
    CONFIG_ROW_BTL_CONTROL,   /* Battle Control: Normal / Custom (controller port per character window) */
    CONFIG_ROW_MOVEMENT,      /* Walk / Run */
    CONFIG_ROW_BTL_SPEED,     /* Battle Speed slider */
    CONFIG_ROW_MSG_SPEED,     /* Field Message slider */
    CONFIG_ROW_HERE_ICON,     /* ON / OFF */
    CONFIG_ROW_WINDOW_COLOR,  /* Normal / Classic */
    CONFIG_ROW_TARGET_WINDOW, /* Auto / Always */
    CONFIG_ROW_VIBRATION,     /* ON / OFF (greyed out without a vibration pad) */
    CONFIG_ROW_COUNT
};

enum { CONFIG_SLIDE_NONE, CONFIG_SLIDE_RIGHT, CONFIG_SLIDE_LEFT }; /* ConfigMenu.sliderDir */
#define CONFIG_SLIDER_FRAMES 5 /* a speed slider step animates over this many frames */
#define CONFIG_SLIDER_W 0x5A /* speed slider track length */
#define CONFIG_RUMBLE_TEST_FRAMES 9 /* vibration test pulse when the Vibration row is set to ON */
#define CONFIG_SCROLL_SPEED 4 /* list scroll by one row: pixels per frame */
#define CONFIG_PAGE_SCROLL_SPEED 9 /* list scroll by a page (L1/R1): pixels per frame */

/* Config screen layout (screen coordinates unless noted) */
#define CONFIG_LIST_X 8 /* option rows: each row is its own WIN_STYLE_LINE box */
#define CONFIG_LIST_Y 0x2A
#define CONFIG_LIST_W 0x12C
#define CONFIG_LIST_ROWS 9 /* visible rows */
#define CONFIG_ROW_H 0x14
#define CONFIG_LIST_H 0xB4 /* CONFIG_LIST_ROWS * CONFIG_ROW_H */
#define CONFIG_TITLE_LABEL_X 0x10 /* "Config" label on the rule above the list */
#define CONFIG_TITLE_LABEL_Y 0x23
#define CONFIG_RULE_Y 0x26
#define CONFIG_ROW_DIV_X 0x70 /* row: etched divider between the title and the options */
#define CONFIG_ROW_TITLE_X 0xF /* row: title */
#define CONFIG_ROW_TEXT_Y 6 /* row: text y (menuConfig_drawText draws 4 higher) */
#define CONFIG_CHOICE_X 0x90 /* row: first of the two options */
#define CONFIG_CHOICE_W 0x5A /* row: option spacing */
#define CONFIG_SLOW_R 0x9C /* slider row: right edge of "Slow" */
#define CONFIG_SLIDER_X 0x9E /* slider row: the track */
#define CONFIG_FAST_X 0x103 /* slider row: "Fast" */
#define CONFIG_SCROLL_ARROW_X 0x12E /* list scroll arrows */
#define CONFIG_SCROLL_UP_Y 0x2C
#define CONFIG_SCROLL_DOWN_Y 0xCF
#define CONFIG_CURSOR_X 0 /* list cursor */
#define CONFIG_CURSOR_Y 0x31
#define CONFIG_SUB_ROW_H 0x11 /* custom windows (button mapping, controller port): row height */
#define CONFIG_SUB_CURSOR_Y 0x33
#define CONFIG_PAD_CURSOR_X 0x66 /* button mapping window cursor */
#define CONFIG_PORT_CURSOR_X 0x65 /* controller port window cursor */
#define CONFIG_EXIT_TEXT_X 0x2A /* "Press Start / Circle to exit." in the second custom window */
#define CONFIG_EXIT_TEXT_Y 8
#if VERSION_ES || VERSION_FR
#define CONFIG_PAD_NEW_LABEL_X WIN_TITLE_X /* button mapping window: "New" / "Normal" column labels (Spanish, French: a longer word) */
#else
#define CONFIG_PAD_NEW_LABEL_X 0xB /* button mapping window: "New" / "Normal" column labels */
#endif
#define CONFIG_PAD_NORMAL_LABEL_X 0x2D
#define CONFIG_PAD_ROW_Y 0xB /* button mapping rows: button icons */
#define CONFIG_PAD_NEW_X 0x10 /* the button now mapped to the action */
#define CONFIG_PAD_ARROW_X 0x27 /* the arrow between them (y + 3) */
#define CONFIG_PAD_NORMAL_X 0x3A /* the action's default button */
#define CONFIG_PAD_TEXT_X 0x54 /* the action (y + 1) */
#define CONFIG_PORT_ROW_Y 0xA /* controller port rows */
#define CONFIG_PORT_NAME_X 0xE /* character name */
#define CONFIG_PORT_ICON0_X 0x60 /* CONFIG_SPRITE_PORT1: dimmed when the character's port bit is set (controller 2) */
#define CONFIG_PORT_ICON1_X 0x92 /* CONFIG_SPRITE_PORT2: dimmed when it is clear (controller 1) */
#define CONFIG_SPRITE_PORT1 0xF8 /* the controller icon marked "1" ([runtime] R44) */
#define CONFIG_SPRITE_PORT2 0x100 /* the controller icon marked "2" ([runtime] R44) */
#define CONFIG_OTZ_SUB_CURSOR 0x10
#define CONFIG_OTZ_SUB_TEXT 0x11 /* custom window contents */
#define CONFIG_OTZ_SUB_WIN 0x12 /* custom windows */
#define CONFIG_OTZ_ARROWS 0x14
#define CONFIG_OTZ_CURSOR 0x15
#define CONFIG_OTZ_RULE 0x16 /* "Config" label and rule */
#define CONFIG_OTZ_ROWS 0x17 /* option rows */

/* g_configMenuText ids */
#define CONFIG_TEXT_PAD_EXIT   0    /* "Press Start to exit." (button mapping window) */
#define CONFIG_TEXT_PORT_EXIT  1    /* "Press Circle to exit." (controller port window) */
#define CONFIG_TEXT_ROW_HELP   2    /* help per row, + CONFIG_ROW_* */
#define CONFIG_TEXT_PAD_HELP   0xF  /* what each mapped button does, + slot */
#define CONFIG_TEXT_PORT_HELP  0x17 /* "Character controls can be assigned to Controller port 1 or 2..." */
                                    /* 24-36: row titles, 37-55: option names, 56-63: button actions */

/* Config menu state (s_menuConfig). */
typedef struct {
    u8 subCursor;      /* row in the custom window */
    u8 charCount;      /* characters listed in the controller port window */
    u8 editing;        /* a custom window is open */
    u8 rumbleTest;     /* vibration was just turned on: rumble for a moment */
    u8 sliderDir;      /* CONFIG_SLIDE_*: slider knob moving */
    u8 sliderTicks;    /* slider move frames (5 per step) */
    u8 rumbleTicks;    /* rumble frames (9) */
    u8 unk7; /* not used by C */
    u8 charPortBit[9]; /* per port window row: bit of the character in the port bits (chr_getClass) */
    u8 charIdx[9];     /* per port window row: character index */
    u8 pad1A[2];
    WinDef wins[2];    /* custom windows: the list and its help line */
    MenuList list;     /* .unk5 = scroll top, .cursor = row */
    u8 *prim;          /* next free primitive */
    u8 *primBufs[2];   /* primitive buffers (0x2000 each), by frame */
    s32 primFree;      /* bytes left in last frame's buffer */
} ConfigMenu;

/* visible rows of the item list (menuConfig_getScrollView) */
typedef struct {
    u8 rows;  /* row count */
    u8 first; /* first item */
    s16 y;    /* y offset */
} ScrollPos;
extern ConfigMenu s_menuConfig;
extern const u8 g_configMenuText[]; /* menu text block */

/* the same word, written through bitfields by menuConfig_setOption */
typedef struct {
    u32 soundMono : 1;
    u32 padCustom : 1;
    u32 cursorMemory : 1;
    u32 atbWait : 1;
    u32 battleCameraFixed : 1;
    u32 battleControlCustom : 1;
    u32 movementRun : 1;
    u32 vibration : 1;
    u32 battleSpeed : 3;
    u32 b11 : 3;
    u32 messageSpeed : 3;
    u32 hereIconOff : 1;
    u32 windowClassic : 1;
    u32 targetWindowAlways : 1;
    u32 charPort : 12;
} ConfigBits;
#define CFG (*(ConfigBits *)&g_gameState->config)
extern RECT s_menuConfigSubRects[2]; /* option window rects */
extern TweenDef s_menuConfigSubOpen; /* custom windows slide in */
extern TweenDef s_menuConfigPadMapClose; /* button mapping window slides out, then menuConfig_closeSubWindow */
extern TweenDef s_menuConfigBattleControlClose; /* port window slides out, then menuConfig_closeSubWindow */
extern s32 s_menuConfigPadBits[PAD_SLOT_COUNT]; /* pad bit per button mapping slot: Cross, Circle, Triangle, Square, L1, R1, L2, R2 */
#if VERSION_JP /* (JP: the strings) */
extern u8 *s_menuConfigSlowText;
extern u8 *s_menuConfigFastText;
#else
extern s32 s_menuConfigSlowText; /* text id "Slow" (slider left label) */
extern s32 s_menuConfigFastText; /* text id "Fast" (slider right label) */
#endif
extern u8 s_menuConfigPadArrow[];
typedef struct {
#if VERSION_JP /* (JP: the action's name) */
    u8 *text;
    u8 icon;
    u8 pad5[3];
#else
    u8 text; /* action name text id */
    u8 icon; /* button sprite */
#endif
} ConfigPadEntry;
extern ConfigPadEntry s_menuConfigPadActions[PAD_SLOT_COUNT];

/* main exe: candidates for ff9.h */
void help_nullHandler(void); /* empty function, passed to help_setCallback as a no-op callback */
extern s32 g_menuScreenFrame; /* = g_menuScreen.unk4, referenced by its own name */

typedef struct {
#if VERSION_JP /* (JP: the strings) */
    u8 *title;
    u8 *options[2];
#else
    u8 title;      /* title text id */
    u8 options[3]; /* option text ids */
#endif
} ConfigText;
extern ConfigText s_menuConfigRowText[CONFIG_ROW_COUNT];
extern void (*s_menuConfigSubInput[])(void);
extern void (*s_menuConfigRowDraw[CONFIG_ROW_COUNT])(RECT *, s32);

void menuConfig_inputList(void);
void menuConfig_inputPadMap(void);
void menuConfig_inputBattleControl(void);
void menuConfig_drawPadMap(void);
void menuConfig_drawBattleControl(void);
void menuConfig_stepSlider(void);
void menuConfig_updateHelp(void);
void menuConfig_input(void);
void menuConfig_draw(void);
void menuConfig_updateAnims(void);
void menuConfig_drawRows(void);
void menuConfig_drawCursor(void);
void menuConfig_setOption(u8);
void menuConfig_openSubWindow(void);
void menuConfig_drawSlider(s32, s32, s32, s32, s32);
void menuConfig_pageUp(MenuList *, u32);
void menuConfig_pageDown(MenuList *, u32);
void menuConfig_drawRow(RECT *, s32, s32);
void menuConfig_drawSubWindows(void);
void menuConfig_drawScrollArrows(void);
void menuConfig_drawChoice(RECT *, s32, s32, s32);
void menuConfig_drawSliderRow(RECT *, s32, s32, s32, s32);
void menuConfig_drawText(s32, s32, s32, s32, s32);
void menuConfig_stepWindows(void);
void menuConfig_stepScroll(void);
void menuConfig_stepRumble(void);
u8 menuConfig_hasVibration(void);
void menuConfig_setRumble(u8);
ScrollPos *menuConfig_getScrollView(MenuList *, ScrollPos *);
ScrollPos *menuConfig_getListView(MenuList *, ScrollPos *);
void menuConfig_getScrollClip(MenuList *, RECT *, RECT *);
void menuConfig_drawScrollRows(void);
void menuConfig_drawSmallText(s32, s32, s32, u8 *, s32);
void menuConfig_drawIcon(s32, s32, s32, s32, u8);
void menuConfig_setPadButton(s32, s32);
u8 menuConfig_isWindowMoving(void);

/* main exe: candidates for ff9.h */
/* slider gauge pieces drawn by ui_drawSpriteDef: left cap, middle (repeated via DR_TWIN), right cap */
typedef struct {
    u8 twX;  /* texture window x */
    u8 twY;  /* texture window y */
    u16 uv;
    u8 w;
    u8 h;
    u8 pad6[2];
} GaugeIcon;
extern GaugeIcon g_sliderGaugeSprites[3];
void SetTexWindow(void *p, RECT *r);

/* LINE_F2 written as whole words */
typedef struct {
    u32 tag;
    u32 rgbc;
    u32 xy0;
    u32 xy1;
} LineWords;
extern u32 s_menuConfigSliderColors[3]; /* gauge line colours */
extern RECT s_menuConfigSliderTexWindow; /* gauge texture window */

/* row title */
#if VERSION_JP
#define CONFIG_DRAW_TITLE(rect, otz, row, pal) \
    menuConfig_drawSmallText((rect)->x + CONFIG_ROW_TITLE_X, (rect)->y + CONFIG_ROW_TEXT_Y, otz, s_menuConfigRowText[row].title, pal)
#else
#define CONFIG_DRAW_TITLE(rect, otz, row, pal) \
    menuConfig_drawText((rect)->x + CONFIG_ROW_TITLE_X, (rect)->y + CONFIG_ROW_TEXT_Y, otz, s_menuConfigRowText[row].title, pal)
#endif

/* Japanese layout over the defaults above */
#if VERSION_JP
extern const u8 s_menuConfigTitle[], s_menuConfigNewLabel[], s_menuConfigNormalLabel[];
#undef CONFIG_CHOICE_W
#define CONFIG_CHOICE_W 0x60
#undef CONFIG_SLIDER_W
#define CONFIG_SLIDER_W 0x78
#undef CONFIG_SLOW_R
#define CONFIG_SLOW_R 0x8C
#undef CONFIG_SLIDER_X
#define CONFIG_SLIDER_X 0x8E
#undef CONFIG_FAST_X
#define CONFIG_FAST_X 0x111
#undef CONFIG_SPRITE_PORT2
#define CONFIG_SPRITE_PORT2 0xF9 /* (JP: the controller icon next to CONFIG_SPRITE_PORT1) */
#endif

/* Functions called before (or without) a declaration in scope (tools/decl_check.py --protos) */
void config_apply(void); /* main */

#endif
