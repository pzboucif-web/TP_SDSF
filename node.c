#include <string.h>
#include <stdio.h>
#include "index.h"

int keyCmp(const char *phone, long long sub, const Entry *e) {
    int c = strcmp(phone, e->phone);
    if (c != 0) {
        return c;
    }

    if (sub < e->sub) return -1;
    if (sub > e->sub) return 1;
    return 0;
}

Entry makeEntry(const char *phone, long long sub, int blk, int slot) {
    Entry e;
    memset(&e, 0, sizeof(Entry));  // Clears padding and trailing string bytes 

    if (phone != NULL) {
        strncpy(e.phone, phone, PHONE_LEN - 1);
        e.phone[PHONE_LEN - 1] = '\0';
    }
    e.sub  = sub;
    e.blk  = blk;
    e.slot = slot;
    return e;
}

int idxOpen(file *f, const char *name, int reset) {
    char mode = reset ? 'N' : 'A';
    open(f, name, mode);

    if (reset || get_header(f, 1) == 0) {
        int metaBlk = alloc_block(f);
        if (metaBlk != IDX_META_BLOCK) {
            /* Safety check: block 1 must be the first allocated block */
            return 0;
        }
        IndexHeader h;
        h.root     = 0;  /* 0 = empty tree (NULL block pointer) */
        h.freeHead = 0;  /* 0 = empty free list */
        metaWrite(f, &h);
    }

    return 1;
}