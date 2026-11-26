#include "ovl_33.h"

#if VERSION_JP
/* JP: the equipment slots' names (s_menuEquipSlotNames in .data points to them), halfwidth katakana */
const u8 s_menuEquipJpStr0[] = "\xB1\xB8\xBE\xBB\xD8:";      /* ｱｸｾｻﾘ: (accessory) */
const u8 s_menuEquipJpStr1[] = "@\xB6\xD7\xC0\xDE  :";      /* ｶﾗﾀﾞ (body) */
const u8 s_menuEquipJpStr2[] = "@\xB3\xC3\xDE   :";         /* ｳﾃﾞ (wrist) */
const u8 s_menuEquipJpStr3[] = "@\xB1\xC0\xCF  :";          /* ｱﾀﾏ (head) */
const u8 s_menuEquipJpStr4[] = "@\xCC\xDE\xB7   :";         /* ﾌﾞｷ (weapon) */
#endif

void menuEquip_init(void) {
    s32 i;
    u8 lv;
    Character *chr;
    EquipMenu *menuAt;

    s_menuEquip.slot = MENU_NO_SLOT;
    s_menuEquip.tab = 0;
    s_menuEquip.state = EQUIP_STATE_TABS;
    s_menuEquip.equipSlot = 0;
    s_menuEquip.listOpen = 0;
    text_setBank(g_equipMenuText);
    help_setCallback(help_nullHandler);
    help_setCursorOnTop(1);
    setRECT(&s_menuEquip.tabRect, EQUIP_TABS_WIN_X, EQUIP_TABS_WIN_Y, EQUIP_TABS_WIN_W, EQUIP_TABS_WIN_H);
    setRECT(&s_menuEquip.infoRect, EQUIP_INFO_WIN_X, EQUIP_INFO_WIN_Y, EQUIP_INFO_WIN_W, EQUIP_INFO_WIN_H);
    setRECT(&s_menuEquip.equipRect, EQUIP_SLOTS_WIN_X, EQUIP_SLOTS_WIN_Y, EQUIP_SLOTS_WIN_W, EQUIP_SLOTS_WIN_H);
    setRECT(&s_menuEquip.abilityRect, EQUIP_ABIL_WIN_X, EQUIP_ABIL_WIN_Y, EQUIP_ABIL_WIN_W, EQUIP_ABIL_WIN_H);
    setRECT(&s_menuEquip.listRect, EQUIP_SLOTS_WIN_X, EQUIP_SLOTS_WIN_Y, EQUIP_SLOTS_WIN_W, EQUIP_SLOTS_WIN_H);
    for (i = 0; i < PARTY_SIZE; i++) {
        lv = 0;
        chr = g_gameState->gameData->party[i];
        menuAt = (EquipMenu *)((u8 *)&s_menuEquip + i); /* &s_menuEquip.initStones[i] would not match */
        if (chr != NULL) {
            lv = chr->stones;
        }
        menuAt->initStones[0] = lv;
    }
    tween_start(&s_menuEquip.listWin, 0, 1);
    menuEquip_setMember(g_menuScreen.member, 0);
    ui_initMemberSwitch(&s_menuEquip.header, g_menuScreen.member, menuEquip_onMemberSwitched);
}

void menuEquip_inputTabs(void) {
    u8 slot;
    s32 next;

    if (g_padRepeat & BTN_CANCEL) {
        snd_playSe(SE_CANCEL);
        menuScreen_open(0);
    } else if (g_padRepeat & BTN_SQUARE) {
        snd_playSe(SE_CURSOR);
        menuScreen_switch(MENU_SCREEN_ABILITY);
    } else if (g_padRepeat & PAD_LEFT) {
        snd_playSe(SE_CURSOR);
        s_menuEquip.tab = s_menuEquip.tab != 0 ? s_menuEquip.tab - 1 : EQUIP_TAB_OFF;
    } else if (g_padRepeat & PAD_RIGHT) {
        snd_playSe(SE_CURSOR);
        s_menuEquip.tab = s_menuEquip.tab >= EQUIP_TAB_OFF ? 0 : s_menuEquip.tab + 1;
    } else if (g_padRepeat & BTN_R1) {
        slot = s_menuEquip.slot;
        next = party_getNextMember(slot);
        if (slot != next) {
            menuEquip_setMember(next, 2);
            snd_playSe(SE_PAGE);
        }
    } else if (g_padRepeat & BTN_L1) {
        slot = s_menuEquip.slot;
        next = party_getPrevMember(slot);
        if (slot != next) {
            menuEquip_setMember(next, 1);
            snd_playSe(SE_PAGE);
        }
    } else if (g_padRepeat & BTN_CONFIRM) {
        if (s_menuEquip.tab == EQUIP_TAB_OPTIMIZE) {
            menuEquip_optimize();
        } else {
            snd_playSe(SE_CURSOR);
            s_menuEquip.state = EQUIP_STATE_SLOT;
        }
    }
}

void menuEquip_inputSlot(void) {
    u8 slot;
    s32 next;

    if (g_padRepeat & BTN_CANCEL) {
        snd_playSe(SE_CANCEL);
        s_menuEquip.state = EQUIP_STATE_TABS;
    } else if (g_padRepeat & PAD_UP) {
        snd_playSe(SE_CURSOR);
        s_menuEquip.equipSlot = s_menuEquip.equipSlot == 0 ? EQUIP_SLOT_COUNT - 1 : s_menuEquip.equipSlot - 1;
    } else if (g_padRepeat & PAD_DOWN) {
        snd_playSe(SE_CURSOR);
        s_menuEquip.equipSlot = s_menuEquip.equipSlot >= EQUIP_SLOT_COUNT - 1 ? 0 : s_menuEquip.equipSlot + 1;
    } else if (g_padRepeat & BTN_R1) {
        slot = s_menuEquip.slot;
        next = party_getNextMember(slot);
        if (slot != next) {
            snd_playSe(SE_PAGE);
            menuEquip_setMember(next, 2);
        }
    } else if (g_padRepeat & BTN_L1) {
        slot = s_menuEquip.slot;
        next = party_getPrevMember(slot);
        if (slot != next) {
            snd_playSe(SE_PAGE);
            menuEquip_setMember(next, 1);
        }
    } else if (g_padRepeat & BTN_CONFIRM) {
        if (s_menuEquip.tab == EQUIP_TAB_EQUIP) {
            snd_playSe(SE_CURSOR);
            menuEquip_buildItemList();
            menuEquip_openList();
        } else {
            menuEquip_removeSlot();
        }
    }
}

void menuEquip_drawInfo(void) {
    EquipStatsIn in;
    EquipStatsOut cur;
    EquipStatsOut out;
    RECT *rect;
    Character *chr;

    rect = &s_menuEquip.infoRect;
    chr = g_gameState->gameData->party[s_menuEquip.slot];
    ui_drawEtchedLine(rect->x + 3, rect->y + EQUIP_INFO_DIV_Y, EQUIP_OTZ_WIN, rect->w - 6);
#if VERSION_JP
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_WIN, (s32)"INFO", UI_LABEL_NORMAL);
#else
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_WIN, g_labelInfo, UI_LABEL_NORMAL);
#endif
    win_drawBox(rect, EQUIP_OTZ_WIN, WIN_STYLE_LINE_RULE);
    ui_drawMemberHeader(rect->x + EQUIP_HEADER_X, rect->y + EQUIP_HEADER_Y, EQUIP_OTZ_TEXT, (MemberSwitch *)&s_menuEquip.header);
    cur.stats[0] = chr->speed;
    cur.stats[1] = chr->strength;
    cur.stats[2] = chr->magic;
    cur.stats[3] = chr->spirit;
    cur.defs[0] = g_weaponTable[chr->equip[0]].attack;
    cur.defs[1] = chr->defense;
    cur.defs[2] = chr->evade;
    cur.defs[3] = chr->magicDef;
    cur.defs[4] = chr->magicEva;
    if (s_menuEquip.state == EQUIP_STATE_LIST && s_menuEquip.list.rows != 0) {
        in.base = *(Bytes8 *)&chr->baseMaxHp;
        in.hp = chr->hp;
        in.mp = chr->mp;
        in.equip = *(Bytes5 *)chr->equip;
        in.support = *(Words2 *)chr->supportAbilities;
        in.equip.b[s_menuEquip.equipSlot] = (s_menuEquip.items + (s_menuEquip.list.cursor + s_menuEquip.list.top))->id;
        chr_calcEquipStats(&in, &out);
        menuEquip_drawStatCompare(&cur, &out);
        return;
    } else if (*(u16 *)&s_menuEquip == EQUIP_TAB_STATE(EQUIP_TAB_OFF, EQUIP_STATE_SLOT) && s_menuEquip.equipSlot != 0) {
        in.base = *(Bytes8 *)&chr->baseMaxHp;
        in.hp = chr->hp;
        in.mp = chr->mp;
        in.equip = *(Bytes5 *)chr->equip;
        in.support = *(Words2 *)chr->supportAbilities;
        in.equip.b[s_menuEquip.equipSlot] = ITEM_NONE;
        chr_calcEquipStats(&in, &out);
        menuEquip_drawStatCompare(&cur, &out);
        return;
    }
    menuEquip_drawStatCompare(&cur, NULL);
}

#if VERSION_JP && !defined(NON_MATCHING) /* (JP: the item's table entry addressed after the icon's argument is stored; the C below has the same effect) */
INCLUDE_ASM("asm/us/ovl_33/nonmatchings/menu_equip", menuEquip_drawEquipment);
#else
void menuEquip_drawEquipment(void) {
    Character *chr;
    RECT *rect;
    s32 i;
    s32 grey;
    u8 sel;
    s32 y8;
    s32 y12;
    s32 y10;
    ItemInfo *it;

    rect = &s_menuEquip.equipRect;
    chr = g_gameState->gameData->party[s_menuEquip.slot];
    if (s_menuEquip.state == EQUIP_STATE_LIST) {
        return;
    }
#if VERSION_JP
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_WIN, (s32)"EQUIPMENT", UI_LABEL_NORMAL);
#elif VERSION_PAL /* (PAL: the title one layer nearer) */
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_WIN - 1, g_labelEquipment, UI_LABEL_NORMAL);
#else
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_WIN, g_labelEquipment, UI_LABEL_NORMAL);
#endif
    win_drawBox(rect, EQUIP_OTZ_WIN, WIN_STYLE_BEVEL);
    win_drawShadow(rect, EQUIP_OTZ_WIN, WIN_STYLE_BEVEL);
#if VERSION_JP /* (JP: the slot's name, no slot sprite) */
    for (i = 0, grey = 2, y8 = EQUIP_SLOT_ITEM_Y, y12 = EQUIP_SLOT_COLON_Y; i < EQUIP_SLOT_COUNT; i++, y12 += EQUIP_SLOT_ROW_H) {
        sel = 0;
        if (s_menuEquip.tab == grey) {
            sel = (i == 0);
        }
        ui_drawSmallDigits(rect->x + EQUIP_SLOT_ICON_X, rect->y + y12, EQUIP_OTZ_TEXT, s_menuEquipSlotNames[i], sel ? grey : TEXT_PAL_WHITE);
#else
    for (i = 0, grey = 2, y8 = EQUIP_SLOT_ITEM_Y, y12 = EQUIP_SLOT_COLON_Y, y10 = EQUIP_SLOT_ICON_Y; i < EQUIP_SLOT_COUNT; i++) {
        sel = 0;
        if (s_menuEquip.tab == grey) {
            sel = (i == 0);
        }
        ui_drawSprite(rect->x + EQUIP_SLOT_ICON_X, rect->y + y10, EQUIP_OTZ_TEXT, i + UI_SPRITE_EQUIP_SLOTS, sel);
        ui_drawSmallDigits(rect->x + EQUIP_SLOT_COLON_X, rect->y + y12, EQUIP_OTZ_TEXT, s_menuEquipColon, sel ? grey : TEXT_PAL_WHITE);
#endif
#if VERSION_JP
        if (chr->equip[i] != ITEM_NONE) {
            it = &g_itemTable[chr->equip[i]];
            ui_drawItemIcon(rect->x + EQUIP_SLOT_ITEM_X, rect->y + y8, EQUIP_OTZ_TEXT, chr->equip[i], !sel);
            text_drawBlock(rect->x + EQUIP_SLOT_NAME_X, rect->y + y8, EQUIP_OTZ_TEXT, g_itemNames + it->name, sel ? grey : TEXT_PAL_WHITE);
        }
        y8 += EQUIP_SLOT_ROW_H;
#else
        if (chr->equip[i] != ITEM_NONE) {
            it = &g_itemTable[chr->equip[i]];
            ui_drawItemIcon(rect->x + EQUIP_SLOT_ITEM_X, rect->y + y8, EQUIP_OTZ_TEXT, chr->equip[i], !sel);
            text_drawBlock(rect->x + EQUIP_SLOT_NAME_X, rect->y + y8, EQUIP_OTZ_TEXT, g_itemNames + it->name, sel ? grey : TEXT_PAL_WHITE);
        }
        y8 += EQUIP_SLOT_ROW_H;
        y12 += EQUIP_SLOT_ROW_H;
        y10 += EQUIP_SLOT_ROW_H;
#endif
    }
}
#endif

void menuEquip_drawAbilities(void) {
    RECT *rect;
    Character *chr;
    u8 *name;
    s32 id;
    s32 ab;
    s32 i;
    s32 y1;
    s32 y2;
    s32 y3;
    s32 k;
    s32 icon;
    s32 ap;
    u8 ok;
    u8 flag;

    rect = &s_menuEquip.abilityRect;
    chr = g_gameState->gameData->party[s_menuEquip.slot];
#if VERSION_JP
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_LIST_TEXT, (s32)"ABILITY", UI_LABEL_NORMAL);
#else
    ui_drawLabel(rect->x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_LIST_TEXT, g_labelAbility, UI_LABEL_NORMAL);
#endif
    ui_drawEtchedLine(rect->x + 3, rect->y + EQUIP_ABIL_DIV_Y, EQUIP_OTZ_WIN, rect->w - 6);
    win_drawBox(rect, EQUIP_OTZ_WIN, WIN_STYLE_LINE_RULE);
    if (s_menuEquip.state < EQUIP_STATE_SLOT) {
        return;
    }
#if VERSION_JP
    ui_drawSmallDigits(rect->x + EQUIP_SLOT_ICON_X, rect->y + (EQUIP_SLOT_COLON_Y - 1), EQUIP_OTZ_TEXT, s_menuEquipSlotNames[s_menuEquip.equipSlot], TEXT_PAL_WHITE);
#else
    ui_drawSprite(rect->x + EQUIP_SLOT_ICON_X, rect->y + (EQUIP_SLOT_ICON_Y - 1), EQUIP_OTZ_TEXT, s_menuEquip.equipSlot + UI_SPRITE_EQUIP_SLOTS, 0);
    ui_drawSmallDigits(rect->x + EQUIP_SLOT_COLON_X, rect->y + (EQUIP_SLOT_COLON_Y - 1), EQUIP_OTZ_TEXT, s_menuEquipColon, TEXT_PAL_WHITE);
#endif
    if (s_menuEquip.state == EQUIP_STATE_SLOT) {
        id = chr->equip[s_menuEquip.equipSlot];
    } else {
        id = s_menuEquip.items[s_menuEquip.list.top + s_menuEquip.list.cursor].id;
    }
    if (id == ITEM_NONE) {
        return;
    }
    ui_drawItemIcon(rect->x + EQUIP_SLOT_ITEM_X, rect->y + (EQUIP_SLOT_ITEM_Y - 1), EQUIP_OTZ_TEXT, id, 1);
    text_drawBlock(rect->x + EQUIP_SLOT_NAME_X, rect->y + (EQUIP_SLOT_ITEM_Y - 1), EQUIP_OTZ_TEXT, g_itemNames + g_itemTable[id].name, TEXT_PAL_WHITE);
    for (i = 0; i < (s32)ARRAY_COUNT(g_itemTable[id].abilities); i++) {
        y3 = i * EQUIP_ABIL_ROW_H;
        y2 = i * EQUIP_ABIL_ROW_H + EQUIP_ABIL_ROW_Y;
        y1 = i * EQUIP_ABIL_ROW_H + (EQUIP_ABIL_ROW_Y + 1);
        ab = g_itemTable[id].abilities[i];
        if (ab == 0) {
            continue;
        }
        if (ab < ABILITY_SUPPORT_FIRST) {
            name = s_menuEquipActionNames + s_menuEquipActionTable[ab].nameOffset;
        } else {
            name = s_menuEquipSupportNames + g_supportAbilities[ab - ABILITY_SUPPORT_FIRST].name;
        }
        if (chr_canLearnAbilities(chr)) {
            ok = chr_findAbilitySlot(chr->info.b.id, ab) >= 0;
            ap = chr_getApNeeded(chr->info.b.id, ab);
            if (ok) {
                if (ab < ABILITY_SUPPORT_FIRST) {
                    icon = UI_SPRITE_ABIL_ACTION;
                } else if (chr_testSupportBit(chr->supportAbilities, ab)) {
                    icon = UI_SPRITE_ABIL_SUPPORT_ON;
                } else {
                    icon = UI_SPRITE_ABIL_SUPPORT_OFF;
                }
            } else {
                if (ab < ABILITY_SUPPORT_FIRST) {
                    icon = UI_SPRITE_ABIL_ACTION_NA;
                } else {
                    icon = UI_SPRITE_ABIL_SUPPORT_NA;
                }
            }
            if (ok) {
                if (ab < ABILITY_SUPPORT_FIRST) {
                    flag = !(s_menuEquipActionTable[ab].flags & 2);
                } else {
                    flag = 1;
                }
                k = EQUIP_ABIL_ROW_Y + 5;
                ui_drawApGauge(rect->x + EQUIP_ABIL_GAUGE_X, rect->y + (y3 + k), EQUIP_OTZ_TEXT, chr_getAp(chr->info.b.id, ab), ap, flag, 0);
            }
            text_drawBlock(rect->x + EQUIP_ABIL_NAME_X, rect->y + y2, EQUIP_OTZ_TEXT, name, ok ? TEXT_PAL_WHITE : TEXT_PAL_GREY);
            ui_drawSprite(rect->x + EQUIP_ABIL_ICON_X, rect->y + y1, EQUIP_OTZ_TEXT, icon, ok ^ 1);
        } else {
            text_drawBlock(rect->x + EQUIP_ABIL_NAME_X, rect->y + y2, EQUIP_OTZ_TEXT, name, TEXT_PAL_GREY);
            ui_drawSprite(rect->x + EQUIP_ABIL_ICON_X, rect->y + y1, EQUIP_OTZ_TEXT, ab < ABILITY_SUPPORT_FIRST ? UI_SPRITE_ABIL_ACTION_NA : UI_SPRITE_ABIL_SUPPORT_NA, 1);
        }
    }
}

#if VERSION_JP
/* JP: the item list's titles per slot (s_menuEquipSlotLabel points to them) */
const u8 s_menuEquipJpStr5[] = "ACCESSORY";
const u8 s_menuEquipJpStr6[] = "ARMOR";
const u8 s_menuEquipJpStr7[] = "WRIST";
const u8 s_menuEquipJpStr8[] = "HEAD";
const u8 s_menuEquipJpStr9[] = "WEAPON";
#endif

void menuEquip_drawList(void) {
    RECT sub;
    MenuView view;
    WinDef *wd = &s_menuEquip.listWin;
    RECT *rect = &wd->rect;
    EquipMenu *menu = &s_menuEquip;
    MenuList *list = &s_menuEquip.list;
    s32 w;
    s32 k = EQUIP_COUNT_LABEL_R;
    s32 i;

    if (menu->listOpen != 0) {
#if VERSION_JP /* (JP: the slot's label from s_menuEquipSlotLabel itself, "NUM" at a fixed place) */
        ui_drawLabel(wd->rect.x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_LIST, (s32)s_menuEquipSlotLabel[menu->equipSlot], UI_LABEL_NORMAL);
        ui_drawLabel(wd->rect.x + EQUIP_COUNT_LABEL_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_LIST, (s32)"NUM", UI_LABEL_NORMAL);
#else
        w = ui_measureLabel((u8 *)g_winLabelStrings.itemCount);
        ui_drawLabel(wd->rect.x + WIN_TITLE_X, rect->y + WIN_TITLE_Y, EQUIP_OTZ_LIST, g_winLabelStrings.labels[s_menuEquipSlotLabel[menu->equipSlot]], UI_LABEL_NORMAL);
        ui_drawLabel(wd->rect.x - (w - k), rect->y + WIN_TITLE_Y, EQUIP_OTZ_LIST, g_winLabelStrings.itemCount, UI_LABEL_NORMAL);
#endif
        win_drawListBox(rect, EQUIP_OTZ_LIST, 1, list);
        menuList_getView(list, &view);
        win_setClip(NULL, EQUIP_OTZ_LIST_TEXT, WIN_STYLE_LINE_RULE);
        for (i = 0; i < view.rows; i++) {
            menuEquip_drawListRow(0, i, view.first + i, &view);
        }
        if (list->scroll & MENULIST_SCROLL_PAGE) {
            menuList_getRowsRect(list, rect, &sub);
            win_setClip(&sub, EQUIP_OTZ_LIST_TEXT, WIN_STYLE_LINE_RULE);
            menuEquip_drawScrollRows();
        }
        if (wd->anim == 0) {
            win_setClip(rect, EQUIP_OTZ_LIST_TEXT, WIN_STYLE_LINE_RULE);
        }
    }
}

#if VERSION_JP
/* JP: the stat names (s_menuEquipBaseStatText / s_menuEquipBattleStatText point to them) */
const u8 s_menuEquipJpStr10[] = "@\xB7\xD8\xAE\xB8";                      /* ｷﾘｮｸ (spirit) */
const u8 s_menuEquipJpStr11[] = "@\xCF\xD8\xAE\xB8";                      /* ﾏﾘｮｸ (magic) */
const u8 s_menuEquipJpStr12[] = "@\xC1\xB6\xD7";                          /* ﾁｶﾗ (strength) */
const u8 s_menuEquipJpStr13[] = "@\xBD\xCA\xDE\xD4\xBB";                  /* ｽﾊﾞﾔｻ (speed) */
const u8 s_menuEquipJpStr14[] = "@\xCF\xCE\xB3\xB6\xB2\xCB";              /* ﾏﾎｳｶｲﾋ (magic evade) */
const u8 s_menuEquipJpStr15[] = "@\xCF\xCE\xB3\xCE\xDE\xB3\xB7\xDE\xAE";  /* ﾏﾎｳﾎﾞｳｷﾞｮ (magic defense) */
const u8 s_menuEquipJpStr16[] = "@\xCC\xDE\xC2\xD8\xB6\xB2\xCB";          /* ﾌﾞﾂﾘｶｲﾋ (evade) */
const u8 s_menuEquipJpStr17[] = "@\xCC\xDE\xC2\xD8\xCE\xDE\xB3\xB7\xDE\xAE"; /* ﾌﾞﾂﾘﾎﾞｳｷﾞｮ (defense) */
const u8 s_menuEquipJpStr18[] = "@\xCC\xDE\xC2\xD8\xBA\xB3\xB9\xDE\xB7";  /* ﾌﾞﾂﾘｺｳｹﾞｷ (attack) */
#endif

void menuEquip_drawStatCompare(EquipStatsOut *cur, EquipStatsOut *new) {
    u8 numText[16];
    RECT *rect;
    s32 i;
    s32 y;
    s32 col;
    u8 diff;
    u8 blink;

    rect = &s_menuEquip.infoRect;
    blink = ((u32)g_menuFrame >> 4) & 1;
    for (i = 0, y = rect->y + EQUIP_BASE_STAT_Y; i < (s32)ARRAY_COUNT(cur->stats); y += EQUIP_STAT_ROW_H, i++) {
#if VERSION_JP /* (JP: the stat names are strings) */
        text_formatNumber(cur->stats[i], numText, 2, TEXT_NUM_ASCII);
        ui_drawSmallDigits(rect->x + EQUIP_STAT_LABEL_X, y, EQUIP_OTZ_TEXT, s_menuEquipBaseStatText[i], TEXT_PAL_WHITE);
#else
        menuEquip_drawStatLabel(rect->x + EQUIP_STAT_LABEL_X, y, EQUIP_OTZ_TEXT, s_menuEquipBaseStatText[i], TEXT_PAL_WHITE);
        text_formatNumber(cur->stats[i], numText, 2, TEXT_NUM_ASCII);
#endif
        ui_drawSmallDigits(rect->x + EQUIP_BASE_STAT_X, y, EQUIP_OTZ_TEXT, numText, TEXT_PAL_WHITE);
        if (new != NULL) {
            diff = cur->stats[i] != new->stats[i];
            if (new->stats[i] >= cur->stats[i]) {
                if (diff) {
                    col = TEXT_PAL_GREEN;
                } else {
                    col = TEXT_PAL_WHITE;
                }
            } else {
                col = TEXT_PAL_RED;
            }
            text_formatNumber(new->stats[i], numText, 2, TEXT_NUM_ASCII);
            ui_drawSmallDigits(rect->x + EQUIP_STAT_ARROW_X, y, EQUIP_OTZ_TEXT, s_menuEquipArrow, (diff && blink) ? TEXT_PAL_WHITE : TEXT_PAL_GREY);
            ui_drawSmallDigits(rect->x + EQUIP_BASE_STAT_NEW_X, y, EQUIP_OTZ_TEXT, numText, col);
        }
    }
    for (i = 0, y = rect->y + EQUIP_BATTLE_STAT_Y; i < (s32)ARRAY_COUNT(cur->defs); y += EQUIP_STAT_ROW_H, i++) {
#if VERSION_JP /* (JP: the stat names are strings) */
        text_formatNumber(cur->defs[i], numText, 3, TEXT_NUM_ASCII);
        ui_drawSmallDigits(rect->x + EQUIP_STAT_LABEL_X, y, EQUIP_OTZ_TEXT, s_menuEquipBattleStatText[i], TEXT_PAL_WHITE);
#else
        menuEquip_drawStatLabel(rect->x + EQUIP_STAT_LABEL_X, y, EQUIP_OTZ_TEXT, s_menuEquipBattleStatText[i], TEXT_PAL_WHITE);
        text_formatNumber(cur->defs[i], numText, 3, TEXT_NUM_ASCII);
#endif
        ui_drawSmallDigits(rect->x + EQUIP_BATTLE_STAT_X, y, EQUIP_OTZ_TEXT, numText, TEXT_PAL_WHITE);
        if (new != NULL) {
            diff = cur->defs[i] != new->defs[i];
            if (new->defs[i] >= cur->defs[i]) {
                if (diff) {
                    col = TEXT_PAL_GREEN;
                } else {
                    col = TEXT_PAL_WHITE;
                }
            } else {
                col = TEXT_PAL_RED;
            }
            text_formatNumber(new->defs[i], numText, 3, TEXT_NUM_ASCII);
            ui_drawSmallDigits(rect->x + EQUIP_STAT_ARROW_X, y, EQUIP_OTZ_TEXT, s_menuEquipArrow, (diff && blink) ? TEXT_PAL_WHITE : TEXT_PAL_GREY);
            ui_drawSmallDigits(rect->x + EQUIP_BATTLE_STAT_NEW_X, y, EQUIP_OTZ_TEXT, numText, col);
        }
    }
}

void menuEquip_drawCursor(void) {
    EquipMenu *menu = &s_menuEquip;
    u16 x;
    u16 k;
    HelpState *h;

    help_setCursorOnTop(menu->state != EQUIP_STATE_TABS);
    if (fade_isBusy() || menu->state == EQUIP_STATE_BUSY) {
        return;
    }
    if (menu->state == EQUIP_STATE_TABS || (g_menuScreenFrame & 3)) {
        h = &g_menuHelp;
        x = s_menuEquipTabCursorX[s_menuEquip.tab][0];
        h->y = menu->tabRect.y + EQUIP_TAB_CURSOR_DY;
        h->otz = EQUIP_OTZ_CURSOR;
        h->x = menu->tabRect.x + x - EQUIP_TAB_CURSOR_LEFT;
        help_drawCursor();
    }
    if (s_menuEquip.state == EQUIP_STATE_SLOT) {
        g_menuHelp.otz = EQUIP_OTZ_SUB_CURSOR;
        g_menuHelp.x = s_menuEquip.equipRect.x - EQUIP_SLOT_CURSOR_LEFT;
        k = s_menuEquip.equipSlot * EQUIP_SLOT_ROW_H + EQUIP_SLOT_CURSOR_DY;
        g_menuHelp.y = s_menuEquip.equipRect.y + k;
        help_drawCursor();
    } else if (s_menuEquip.state == EQUIP_STATE_LIST) {
        g_menuHelp.otz = EQUIP_OTZ_SUB_CURSOR;
        g_menuHelp.x = s_menuEquip.listWin.rect.x - EQUIP_LIST_CURSOR_LEFT;
        k = s_menuEquip.list.cursor * EQUIP_LIST_ROW_H + EQUIP_LIST_CURSOR_DY;
        g_menuHelp.y = s_menuEquip.listWin.rect.y + k;
        help_drawCursor();
    }
}

void menuEquip_optimize(void) {
    s32 best;
    s32 i;
    s32 j;
    s32 max;
    s32 kind;
    s32 cur;
    Character *chr;
    ItemSlot *invSlot;
    ItemInfo *it;

    best = 0;
    i = 0;
    chr = g_gameState->gameData->party[s_menuEquip.slot];
    kind = chr_getDefaultSet(chr);
    for (; i < EQUIP_SLOT_COUNT; i++) {
        if (chr->equip[i] != ITEM_NONE) {
            cur = g_itemTable[chr->equip[i]].rank;
        } else {
            cur = -1;
        }
        for (j = 0, max = -1, invSlot = g_gameState->gameData->items.slots; j < ITEM_SLOT_COUNT; j++, invSlot++) {
            if (invSlot->count != 0) {
                it = &g_itemTable[invSlot->id];
                if ((it->slots & s_menuEquipOptSlotMask[i]) && (it->equipMask & s_menuEquipOptCharMask[kind])) {
                    if (it->rank > max) {
                        max = it->rank;
                        best = invSlot->id;
                    }
                }
            }
        }
        if (cur < max) {
            if (chr->equip[i] != ITEM_NONE) {
                item_add(chr->equip[i], 1);
            }
            if (item_remove(best, 1) != 0) {
                chr->equip[i] = best;
            }
        }
    }
    menuEquip_applyEquip(chr);
    snd_playSe(SE_SET);
}

void menuEquip_dropUnlearnedSupport(Character *chr) {
    s32 i;
    s32 j;
    AbilityEntry *ability;
    ItemInfo *it;
    s32 id;

    if (chr_canLearnAbilities(chr)) {
        memset(s_menuEquipTaught, 0, SUPPORT_COUNT);
        for (i = 0; i < EQUIP_SLOT_COUNT; i++) {
            if (chr->equip[i] != ITEM_NONE) {
                it = &g_itemTable[chr->equip[i]];
                for (j = 0; j < (s32)ARRAY_COUNT(it->abilities); j++) {
                    id = it->abilities[j];
                    if (id != 0) {
                        if (id >= ABILITY_SUPPORT_FIRST) {
                            s_menuEquipTaught[id - ABILITY_SUPPORT_FIRST] = 1;
                        }
                    }
                }
            }
        }
        ability = g_abilityRows[chr->info.b.row];
        for (i = 0; i < ABILITY_MAX; i++, ability++) {
            if (ability->id >= ABILITY_SUPPORT_FIRST && chr_hasSupportAbility(chr->info.b.id, ability->id)) {
                if (s_menuEquipTaught[ability->id - ABILITY_SUPPORT_FIRST] == 0 && chr->ap[i] < ability->ap) {
                    chr_setSupportAbility(chr->info.b.id, ability->id, 0);
                    if (chr->maxStones - chr->stones >= g_supportAbilities[ability->id - ABILITY_SUPPORT_FIRST].stones) {
                        chr->stones += g_supportAbilities[ability->id - ABILITY_SUPPORT_FIRST].stones;
                    } else {
                        chr->stones = chr->maxStones;
                    }
                }
            }
        }
    }
}

void menuEquip_buildItemList(void) {
    ItemSlot swap;
    ItemInfo *it;
    s32 count;
    s32 i;
    s32 j;
    u16 charMask;
    u8 slot;
    u8 idA;
    u8 idB;
    u8 ra;
    u8 rb;

    count = 0;
    charMask = s_menuEquipCharMask[chr_getDefaultSet(g_gameState->gameData->party[s_menuEquip.slot])];
    slot = s_menuEquipSlotMask[s_menuEquip.equipSlot];
    s_menuEquip.items[0].id = ITEM_NONE;
    for (i = 0; i < ITEM_SLOT_COUNT; i++) {

        if (g_gameState->gameData->items.slots[i].count != 0) {
            it = &g_itemTable[g_gameState->gameData->items.slots[i].id];
            if ((it->equipMask & charMask) && (it->slots & slot)) {
                s_menuEquip.items[count] = g_gameState->gameData->items.slots[i];
                count++;
            }
        }
    }
    for (i = 0; i < count - 1; i++) {
        for (j = i + 1; j < count; j++) {
            idA = s_menuEquip.items[i].id;
            idB = s_menuEquip.items[j].id;
            ra = g_itemTable[idA].rank;
            rb = g_itemTable[idB].rank;
            if ((ra == rb && idB < idA) || rb < ra) {
                swap = s_menuEquip.items[i];
                s_menuEquip.items[i] = s_menuEquip.items[j];
                s_menuEquip.items[j] = swap;
            }
        }
    }
    menuList_init(&s_menuEquip.list, count, EQUIP_LIST_ROWS, 1, EQUIP_SLOTS_WIN_H);
}

void menuEquip_updateHelp(void) {
    Character *chr;
    u8 *help;
    s32 id;
    ItemSlot *invSlot;
    MenuList *list;

    chr = g_gameState->gameData->party[s_menuEquip.slot];
    g_menuHelp.text = NULL;
    if (s_menuEquip.state == EQUIP_STATE_TABS) {
        help = s_menuEquipHelpBuf;
        g_menuHelp.text = help;
        text_setStringArg(0, s_menuEquipHelpArg);
        text_copy(g_menuHelp.text, text_get(s_menuEquip.tab + EQUIP_TEXT_TAB_HELP));
        text_append(g_menuHelp.text, text_get(EQUIP_TEXT_TO_ABILITY));
    } else if (s_menuEquip.state == EQUIP_STATE_SLOT) {
        id = chr->equip[s_menuEquip.equipSlot];
        if (id == ITEM_NONE) {
            g_menuHelp.text = text_get(EQUIP_TEXT_NOTHING);
        } else {
            g_menuHelp.text = s_menuEquipItemHelp + g_itemTable[id].help;
        }
    } else if (s_menuEquip.state == EQUIP_STATE_LIST && (list = &s_menuEquip.list)->rows != 0) {
        invSlot = s_menuEquip.items + (list->top + list->cursor);
        if (invSlot->count != 0) {
            g_menuHelp.text = s_menuEquipItemHelp + g_itemTable[invSlot->id].help;
        }
    }
}

void menuEquip_update(void) {
    menuEquip_input();
    menuEquip_draw();
    menuEquip_updateAnims();
}

void menuEquip_exit(void) {
    g_menuScreenMember = s_menuEquip.slot;
    win_closeAllNow();
    help_setCursorOnTop(1);
    help_setCallback(NULL);
}

void menuEquip_input(void) {
    void (*fn)(void);

    if (!fade_isBusy()) {
        fn = s_menuEquipInput[s_menuEquip.state];
        if (fn != NULL) {
            fn();
        }
    }
}

void menuEquip_draw(void) {
    menuEquip_drawTabs();
    menuEquip_drawInfo();
    menuEquip_drawEquipment();
    menuEquip_drawAbilities();
    menuEquip_drawList();
    menuEquip_drawCursor();
}

void menuEquip_updateAnims(void) {
    if (help_isOpen()) {
        menuEquip_updateHelp();
    }
    if (s_menuEquip.state == EQUIP_STATE_LIST && s_menuEquip.list.scroll != 0) {
        menuList_update(&s_menuEquip.list);
    }
    if (s_menuEquip.listWin.anim != 0) {
        tween_step(&s_menuEquip.listWin);
    }
    if (s_menuEquip.header.active != 0) {
        ui_updateMemberSwitch(&s_menuEquip.header);
    }
}

void menuEquip_inputList(void) {
    if (s_menuEquip.list.scroll == 0) {
        if (g_padRepeat & BTN_CANCEL) {
            snd_playSe(SE_CANCEL);
            menuEquip_closeList();
            return;
        }
        if (g_padRepeat & BTN_CONFIRM) {
            menuEquip_equipSelected();
            return;
        }
        menuList_input(&s_menuEquip.list, g_padRepeat);
    }
}

void menuEquip_drawTabs(void) {
    RECT *rect;
    s32 i;

    rect = &s_menuEquip.tabRect;
    win_drawBox(rect, EQUIP_OTZ_WIN, WIN_STYLE_BEVEL);
    win_drawShadow(rect, EQUIP_OTZ_WIN, WIN_STYLE_BEVEL);
    for (i = 0; i < (s32)ARRAY_COUNT(s_menuEquipTabX); i++) {
        text_drawBlock(rect->x + s_menuEquipTabX[i], rect->y + EQUIP_TAB_TEXT_Y, EQUIP_OTZ_TEXT, text_get(i), TEXT_PAL_WHITE);
    }
}

void menuEquip_drawScrollRows(void) {
    MenuView view;
    s32 i;

    menuList_getPageView(&s_menuEquip.list, &view);
    for (i = 0; i < view.rows; i++) {
        menuEquip_drawListRow(0, i, view.first + i, &view);
    }
}

void menuEquip_drawListRow(s32 col, s32 row, s32 i, MenuView *view) {
    WinDef *w;
    ItemSlot *invSlot;
    s32 x;
    s32 y;
    u8 numText[16];

    invSlot = s_menuEquip.items + i;
    x = s_menuEquip.listWin.rect.x;
    w = &s_menuEquip.listWin;
    y = w->rect.y + row * EQUIP_LIST_ROW_H + view->y;
    ui_drawItemIcon(x + EQUIP_LIST_ICON_X, y, EQUIP_OTZ_LIST_TEXT, invSlot->id, 1);
    text_drawBlock(x + EQUIP_LIST_NAME_X, y, EQUIP_OTZ_LIST_TEXT, g_itemNames + g_itemTable[invSlot->id].name, TEXT_PAL_WHITE);
    text_formatNumber(invSlot->count, numText, 2, TEXT_NUM_ASCII);
    ui_drawSmallDigits(x + EQUIP_LIST_COUNT_X, y + 4, EQUIP_OTZ_LIST_TEXT, numText, TEXT_PAL_WHITE);
}

void menuEquip_openList(void) {
    WinDef *w = &s_menuEquip.listWin;

    w->rect = s_menuEquip.listRect;
    s_menuEquip.listOpen = 1;
    s_menuEquip.state = EQUIP_STATE_BUSY;
    tween_start(w, &s_menuEquipListOpen, 1);
}

void menuEquip_closeList(void) {
    WinDef *w = &s_menuEquip.listWin;

    s_menuEquip.state = EQUIP_STATE_BUSY;
    tween_start(w, &s_menuEquipListClose, 0);
}

void menuEquip_onListOpened(void) {
    s_menuEquip.state = EQUIP_STATE_LIST;
}

void menuEquip_onListClosed(void) {
    s_menuEquip.state = EQUIP_STATE_SLOT;
    s_menuEquip.listOpen = 0;
}

void menuEquip_equipSelected(void) {
    GameState *gs;
    EquipMenu *menu;
    MenuList *list;
    Character *chr;
    s32 old;
    s32 item;

    gs = g_gameState;
    menu = &s_menuEquip;
    list = &menu->list;
    chr = gs->gameData->party[menu->slot];
    old = chr->equip[menu->equipSlot];
    item = menu->items[list->top + list->cursor].id;
    if (list->rows == 0) {
        snd_playSe(SE_BUZZER);
        return;
    }
    if (old != ITEM_NONE) {
        item_add(old, 1);
    }
    if (item_remove(item, 1) != 0) {
        chr->equip[menu->equipSlot] = item;
        menuEquip_applyEquip(chr);
        menuEquip_closeList();
    }
    snd_playSe(SE_SET);
}

void menuEquip_removeSlot(void) {
    s32 se;
    Character *chr;
    u8 ok;
    u8 old;

    ok = 0;
    if (s_menuEquip.equipSlot != 0) {
        chr = g_gameState->gameData->party[s_menuEquip.slot];
        old = chr->equip[s_menuEquip.equipSlot];
        if (old != ITEM_NONE) {
            item_add(old, 1);
            chr->equip[s_menuEquip.equipSlot] = ITEM_NONE;
            menuEquip_applyEquip(chr);
            ok = 1;
        }
    }
    se = SE_SET;
    if (!ok) {
        se = SE_BUZZER;
    }
    snd_playSe(se);
}

void menuEquip_onMemberSwitched(void) {
    s_menuEquip.state = s_menuEquip.savedState;
}

void menuEquip_setMember(s32 slot, s32 dir) {
    u8 prevState;

    ui_startMemberSwitch(&s_menuEquip.header, s_menuEquip.slot, slot, dir);
    if (dir != 0) {
        prevState = s_menuEquip.state;
        s_menuEquip.state = EQUIP_STATE_BUSY;
        s_menuEquip.savedState = prevState;
    }
    s_menuEquip.slot = slot;
}

void menuEquip_applyEquip(Character *chr) {
    menuEquip_dropUnlearnedSupport(chr);
    chr_updateStats(chr);
    chr->info.b.kind = chr_calcAppearance(chr->info.b.id, (chr->classFlags >> 4) & 1, chr->equip);
}

#if !VERSION_JP /* (JP: the stat names are strings, drawn with ui_drawSmallDigits) */
void menuEquip_drawStatLabel(s32 x, s32 y, s32 z, u8 id, s32 color) {
    text_drawBlock(x, y - 4, z, text_get(id), color);
}

INCLUDE_RODATA("asm/us/ovl_33/nonmatchings/menu_equip", s_menuEquipColon);
#endif

INCLUDE_RODATA("asm/us/ovl_33/nonmatchings/menu_equip", g_equipMenuText);
