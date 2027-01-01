#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "index.h"

#ifndef NB_BLOCK
#define NB_BLOCK 0              // "null" block nr (blocks start at 1)
#endif

#define IDX_BLOCK_SIZE ((int)sizeof(Node))

//Mosa3idat
static void idxERR(const char *op, int b)
{
    fprintf(stderr, "Index error: %s failed (block %d)\n", op, b);
    exit(EXIT_FAILURE);
}

static void metaRead(file *f, IndexHeader *h)
{
    unsigned char buf[sizeof(Node)];

    if (!readBlock(f, IDX_META_BLOCK, buf))
        idxERR("metadata read", IDX_META_BLOCK);
    memcpy(h, buf, sizeof *h);
}

static void metaWrite(file *f, const IndexHeader *h)
{
    unsigned char buf[sizeof(Node)] = {0};

    memcpy(buf, h, sizeof *h);
    if (!writeBlock(f, IDX_META_BLOCK, buf))
        idxERR("metadata write", IDX_META_BLOCK);
}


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

int idxOpen(file *f, const char *name, int reset) /* reset != 0 : create the idx from scratch.
                                                     reset == 0 : reopen it, or create it if it does not exist*/
{
    if (f == NULL || name == NULL)
        return 0;

    if (!reset) {
        FILE *probe = fopen(name, "rb");
        if (probe != NULL) {
            fclose(probe);
            if (!open(f, name, 'E', IDX_BLOCK_SIZE))
                return 0;
            if (getHeader(f, 1) < IDX_META_BLOCK) {
                close(f);       
                return 0;
            }
            return 1;
        }
    }

    if (!open(f, name, 'N', IDX_BLOCK_SIZE))
        return 0;
    if (allocBlock(f) != IDX_META_BLOCK) {
        close(f);
        return 0;
    }

    IndexHeader h = { NB_BLOCK, NB_BLOCK };
    metaWrite(f, &h);
    return 1;
}

void nodeRead(file *f, int b, Node *x)
{
    if (b <= IDX_META_BLOCK || !readBlock(f, b, x))
        idxERR("node read", b);
}

void nodeWrite(file *f, int b, const Node *x)
{
    if (b <= IDX_META_BLOCK || !writeBlock(f, b, x))
        idxERR("node write", b);
}

int nodeAlloc(file *f)
{
    IndexHeader h;
    metaRead(f, &h);

    if (h.freeHead != NB_BLOCK) {
        int b = h.freeHead;
        Node x;

        nodeRead(f, b, &x);
        h.freeHead = x.next;
        metaWrite(f, &h);
        return b;
    }

    int b = allocBlock(f);
    if (b <= IDX_META_BLOCK)
        idxERR("block allocation", b);
    return b;
}

void nodeFree(file *f, int b) // Pushes block b on the free list (we dont free the same node twice, so no need to check if b is already free)
{
    IndexHeader h;
    Node x;

    metaRead(f, &h);

    memset(&x, 0, sizeof x);
    x.next = h.freeHead;
    nodeWrite(f, b, &x);

    h.freeHead = b;
    metaWrite(f, &h);
}

void idxSetRoot(file *f, int root)
{
    IndexHeader h;
    metaRead(f, &h);            //keep freeHead unchanged 
    h.root = root;
    metaWrite(f, &h);
}

int idxGetRoot(file *f)
{
    IndexHeader h;
    metaRead(f, &h);
    return h.root;
}

