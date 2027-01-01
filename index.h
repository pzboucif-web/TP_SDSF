#ifndef INDEX_H
#define INDEX_H
#include "abstract_machine.h"
#include "communications.h"

#define MAXK 5                      // Max nr of index entries stored in a node 

// B-tree parameters
#define BT_DEG   ((MAXK + 1) / 2)   // Minimum degree
#define BT_MAX (2 * BT_DEG - 1)     // Max nr of keys in a B-tree node
#define BT_MIN (BT_DEG - 1)         // Min nr of keys in a non-root node

// B+ tree parameters
#define BP_MAX (MAXK - 1)           // Max nr of entries in a B+ tree node
#define BP_MIN ((BP_MAX + 1) / 2)   // Min occupancy 

// First block reserved for index metadata
#define IDX_META_BLOCK 1

typedef struct {
    char phone[PHONE_LEN];
    long long sub;                   // comID
    int blk;                         // Data block nr
    int slot;                        // Position in data block
} Entry;

/* 
   Index metadata is Stored in the first block of the index file
*/
typedef struct {
    int root;                         // Root node block nr
    int freeHead;                     // First available free node
} IndexHeader;

/*
   B-tree / B+ tree node
*/
typedef struct {
    int leaf;                          // 1 = leaf, 0 = internal node
    int n;                             // Nr of keys in the node
    int next;                          // Next B+ leaf / free-list link
    Entry e[MAXK];                     // Index entries
    int child[MAXK + 1];               // Child block numbers
} Node;

#if MAXK < 5
#error Insufficient node capacity
#endif

//Index entry operations
typedef void (*EntryVisit)(const Entry *e, void *ctx);
int keyCmp(const char *phone, long long sub, const Entry *e);
Entry makeEntry(const char *phone, long long sub, int blk, int slot);

//Index file and node management 
int idxOpen(file *f, const char *name, int reset);
void nodeRead(file *f, int b, Node *x);
void nodeWrite(file *f, int b, const Node *x);
int nodeAlloc(file *f);
void nodeFree(file *f, int b);
int idxGetRoot(file *f);
void idxSetRoot(file *f, int root);

// B-tree operations
void btInsert(file *f, Entry k);
int btDelete(file *f, const char *phone, long long sub);
int btUpdate(file *f, Entry k);
void btScan(file *f, const char *phone, EntryVisit v, void *ctx);

// B+ tree operations
void bpInsert(file *f, Entry k);
int bpDelete(file *f, const char *phone, long long sub);
int bpUpdate(file *f, Entry k);
int bpFind(file *f, const char *phone, long long sub, Entry *out);
void bpScan(file *f, const char *phone, EntryVisit v, void *ctx);

void idxStats(file *f, int isBPlus, const char *title);

#endif