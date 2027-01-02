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

// Prefix B+ tree parameters
#define NAME_LEN    64      /* Taille max d'un nom d'abonné */
#define PBP_MAX     4       /* Ordre max (max clés par nœud) */
#define PBP_MIN     (PBP_MAX / 2)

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





//============= Prefix B+ tree =============

typedef struct {
    char name[NAME_LEN];    /* Clé principale : nom de l'abonné */
    char phone[PHONE_LEN];  /* Sous-clé unique en cas d'homonymes */
    int  blk;               /* Numéro de bloc dans Subscribers (LOVnS) */
    int  slot;              /* Décalage / position dans le bloc */
} PbpEntry;

typedef struct {
    char prefix[NAME_LEN];  /* Plus court préfixe séparateur */
} PbpSep;

typedef struct {
    int leaf;                       /* 1 = feuille, 0 = nœud interne */
    int n;                          /* Nombre d'éléments utilisés */
    int next;                       /* Chaînage des feuilles (0 si fin) */
    PbpEntry e[PBP_MAX];            /* Rempli si leaf == 1 */
    PbpSep   sep[PBP_MAX];          /* Rempli si leaf == 0 */
    int      child[PBP_MAX + 1];    /* Fils (si leaf == 0) */
} PbpNode;

typedef void (*PbpVisit)(const PbpEntry *e, void *ctx);
int  pbpOpen(file *f, const char *name, int reset);
void pbpNodeRead(file *f, int b, PbpNode *x);
void pbpNodeWrite(file *f, int b, const PbpNode *x);
int  pbpNodeAlloc(file *f);
void pbpNodeFree(file *f, int b);

int  pbpFind(file *f, const char *name, const char *phone, PbpEntry *out);
void pbpScan(file *f, const char *name, PbpVisit v, void *ctx);
int  pbpInsert(file *f, const char *name, const char *phone, int blk, int slot);
int  pbpUpdate(file *f, const char *name, const char *phone, int blk, int slot);
int  pbpDelete(file *f, const char *name, const char *phone);

// ==================== Idx1_num ==================== 

#ifndef PHONE_LEN
#define PHONE_LEN 11 /* 10 chiffres + '\0' */
#endif

typedef struct {
    char key[PHONE_LEN]; /* Plus grand phoneNum du bloc (maxKey) */
    int  blk;            /* Numero du bloc dans le fichier Subscribers */
} Idx1Entry;

typedef struct {
    Idx1Entry *tab;      /* Tableau trie par ordre croissant sur 'key' */
    int n;               /* Nombre d'entrees (blocs actuellement indexes) */
    int cap;             /* Capacite allouee en memoire */
} Idx1Table;

#define IDX1_MAX_PER_BLK 64 // nb of entries of Idx1 per block 

typedef struct {
    int n;                               /* Nombre d'entrees dans ce bloc */
    Idx1Entry tab[IDX1_MAX_PER_BLK];     /* Les entrees du bloc */
} Idx1Block;

/* Prototypes des fonctions (a implementer dans idx1_num.c ou subscribers.c) */
void idx1Init(Idx1Table *idx);
void idx1Free(Idx1Table *idx);
int  idx1Save(const Idx1Table *idx, file *f);
int  idx1Load(Idx1Table *idx, file *f);

int  idx1FindBlock(const Idx1Table *idx, const char *phone);
void idx1InsertOrUpdate(Idx1Table *idx, const char *key, int blk);
void idx1RemoveBlock(Idx1Table *idx, int blk);




void idxStats(file *f, int isBPlus, const char *title);

#endif