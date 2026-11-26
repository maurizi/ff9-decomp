#include "ff9.h"

#if !VERSION_JP /* (JP: db_lookup and db_getSize first, db_init and db_quit last) */
void db_init(void) {
    db_clear();
}

void db_quit(void) {
}

void db_clear(void) {
    s32 i;

    g_dbList.unk0 = 0;
    g_dbList.count = 0;
    for (i = 15; i >= 0; i--) {
        g_dbList.dbs[i] = 0;
    }
}

s32 db_register(s32 db, s32 unused) {
    g_dbList.dbs[g_dbList.count] = db;
    g_dbList.count++;
    return 0;
}

s32 db_unregister(void *db) {
    s32 i;

    for (i = g_dbList.count - 1; i >= 0; i--) {
        if (g_dbList.dbs[i] == db) {
            g_dbList.dbs[i] = g_dbList.dbs[g_dbList.count - 1];
            g_dbList.count--;
            return 0;
        }
    }
    return -1;
}

void *db_lookupRegistered(s32 mode, s32 key, s32 subKey) {
    s32 i;
    s32 val = -1; /* db_lookup result, then the NULL-or-(-1) mode bit (separate locals don't match) */
    void *result;

    for (i = g_dbList.count - 1; i >= 0; i--) {
        val = db_lookup((s32)g_dbList.dbs[i], mode, key, subKey);
        if (val != -1) {
            return (void *)val;
        }
    }
    result = (void *)-1;
    if (val == -1) {
        val = mode & 1;
        result = NULL;
        if (val != 0) {
            result = (void *)-1;
        }
    }
    return result;
}

#endif

s32 db_lookup(s32 db, s32 mode, s32 key, s32 subKey) {
    u8 *base = (u8 *)db;
    u32 *ent;
    s32 i;
    s32 typeCount;
    s32 j;
    s32 cnt;
    s32 type;
    u8 *blk;
    u16 *ids;
    u32 *ofs;
    u32 *ofsEnt;
    s32 hi;
    s32 lo;
    s32 subResult;

    if (base == NULL) {
        return 0;
    }
    ent = (u32 *)(base + 4);
    hi = (key >> 16) & 0xFF;
    typeCount = base[1];
    lo = key & 0xFFFF;
    for (i = 0; i < typeCount; i++, ent++) {
        blk = (u8 *)*ent;
        type = DB_ENTRY_KIND((u32)blk);
        if (type == hi) {
            blk = (u8 *)ent + ((u32)blk & DB_ENTRY_OFS);
            cnt = blk[1];
            if (mode == DB_GET_BLOCK) {
                return (s32)blk;
            }
            ids = (u16 *)(blk + 4);
            if (mode == DB_GET_COUNT) {
                return cnt;
            }
            ofs = (u32 *)((u8 *)ids + cnt * 2);
            if ((s32)ofs & 3) {
                ofs = (u32 *)((u8 *)ofs - (((s32)ofs & 3) - 4));
            }
            if (mode == DB_GET_KEY_AT) {
                return (type << 16) | ids[lo];
            }
            if (mode == DB_GET_AT) {
                ofsEnt = &ofs[lo];
                return (s32)ofsEnt + (*ofsEnt & DB_ENTRY_OFS);
            }
            for (j = 0; j < cnt; j++) {
                if (*ids == lo) {
                    switch (mode) {
                    case DB_GET_ADDR:
                        do {
                        } while (0);
                        return (s32)ofs + (*ofs & DB_ENTRY_OFS);
                    case DB_GET_SIZE:
                        return (ofs[1] & DB_ENTRY_OFS) - (ofs[0] & DB_ENTRY_OFS) + 4;
                    case DB_GET_KEY_AT_IN:
                        subResult = db_lookup(db, DB_GET_KEY_AT, subKey, 0);
                        return subResult;
                    case DB_GET_AT_IN:
                        subResult = db_lookup(db, DB_GET_AT, subKey, 0);
                        return subResult;
                    case DB_GET_COUNT_IN:
                        subResult = db_lookup(db, DB_GET_COUNT, subKey, 0);
                        return subResult;
                    default:
                        return -1;
                    }
                }
                ids++;
                ofs++;
            }
        }
    }
    return -1;
}

s32 db_getSize(s32 db) {
    u8 *base = (u8 *)db;
    u32 *lastEnt;
    u8 *blk;
    u32 *endEnt;
    s32 k;
    s32 tmp; /* entry count, then the id table size (separate locals don't match) */
    s32 misalign;

    if (base == NULL || base[0] != DB_MAGIC) {
        return -1;
    }
    tmp = base[1];
    if (tmp <= 0) {
        return 4;
    }
    lastEnt = (u32 *)base + tmp;
    blk = (u8 *)lastEnt + (*lastEnt & DB_ENTRY_OFS);
    k = blk[1];
    tmp = k * 2 + 4;
    misalign = tmp & 3;
    if (misalign != 0) {
        tmp += 4 - misalign;
    }
    endEnt = (u32 *)(blk + tmp + k * 4);
    return (u8 *)endEnt + (*endEnt & DB_ENTRY_OFS) - base;
}

#if VERSION_JP
void db_clear(void) {
    s32 i;

    g_dbList.unk0 = 0;
    g_dbList.count = 0;
    for (i = 15; i >= 0; i--) {
        g_dbList.dbs[i] = 0;
    }
}

s32 db_register(s32 db, s32 unused) {
    g_dbList.dbs[g_dbList.count] = db;
    g_dbList.count++;
    return 0;
}

s32 db_unregister(void *db) {
    s32 i;

    for (i = g_dbList.count - 1; i >= 0; i--) {
        if (g_dbList.dbs[i] == db) {
            g_dbList.dbs[i] = g_dbList.dbs[g_dbList.count - 1];
            g_dbList.count--;
            return 0;
        }
    }
    return -1;
}

void *db_lookupRegistered(s32 mode, s32 key, s32 subKey) {
    s32 i;
    s32 val = -1; /* db_lookup result, then the NULL-or-(-1) mode bit (separate locals don't match) */
    void *result;

    for (i = g_dbList.count - 1; i >= 0; i--) {
        val = db_lookup((s32)g_dbList.dbs[i], mode, key, subKey);
        if (val != -1) {
            return (void *)val;
        }
    }
    result = (void *)-1;
    if (val == -1) {
        val = mode & 1;
        result = NULL;
        if (val != 0) {
            result = (void *)-1;
        }
    }
    return result;
}

void db_init(void) {
    db_clear();
}

void db_quit(void) {
}
#endif
