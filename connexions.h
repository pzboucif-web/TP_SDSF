/* Connexions: TnOF file + Idx4_num (B+ tree on phoneNum). */
#ifndef CONNEXION_H
#define CONNEXION_H
#include "abstract_machine.h"
#include "communications.h"    // Provides PHONE_LEN, DTS_LEN, compareDTS 

#define MAX_CONN 10            // Max nr of connexions per block
#define DEFAULT_LOAD 0.75

typedef struct {
    char timestamp[DTS_LEN];
    char phoneNum[PHONE_LEN];
    int  x, y;
    int  stID;
} Connexion;

typedef struct {
    Connexion tab[MAX_CONN]; 
    int nbConn;            
} ConnBlock;

int  connOpen(file *data, file *idx, int reset);
void connClose(file *data, file *idx);

// TnOF + Idx4_num (B+ tree) operations 
int  connInsert(file *data, file *idx, const char *timestamp, const char *phone, int x, int y, int stID);
int  connDeleteInactive(file *data, file *idx, const char *cutoff);
void connBulkLoad(file *data, file *idx, int n, char phones[][PHONE_LEN], int nphones, const int *stationIDs, int nstations);

/* Query & referential-integrity helpers */
int  connGetLatest(file *data, file *idx, const char *phone, Connexion *out);
int  connHasStationRef(file *data, int stID);

// Traversal, display & stats
void connTraverse(file *data, void (*fn)(const Connexion *, void *), void *ctx);
void connPrint(const Connexion *r, void *unused);
void connStats(file *data);

#endif 