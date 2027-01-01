/* Communications: TnOF file + Idx2_num (B-tree on phoneNum). */
#ifndef COMMUNICATION_H
#define COMMUNICATION_H

#include "abstract_machine.h"

#define PHONE_LEN 11           // 10 chars + '\0' 
#define DTS_LEN    20          // "DD-MM-YYYY HH:MM:SS" + '\0' 
#define MAX_COMM 10            // Max nr of communications per block
#define DEFAULT_LOAD 0.75

typedef struct {
    int  comID;
    char phoneNum[PHONE_LEN];
    char start[DTS_LEN];
    char end[DTS_LEN];
    char status;                       // 'O' 'T' or 'D'
} Communication;

typedef struct {
    Communication tab[MAX_COMM]; 
    int nbComm;            
} CommBlock;

typedef struct { 
    file data, idx; 
    int nextID;
} CommStore;

int  commOpen(CommStore *s, int reset);
void commClose(CommStore *s);

// TnOF + Index operations 

int  commStart(CommStore *s, const char *phone, const char *start);
int  commFinish(CommStore *s, int comID, const char *end, char status);
int  commPurge(CommStore *s, const char *cutoff);
void commBulkLoad(CommStore *s, int n, char phones[][PHONE_LEN], int nphones);

// Search, traversal, display & stats

int  commSearchByID(CommStore *s, int comID, int *blkOut, int *posOut, Communication *recOut);
void commTraverse(CommStore *s, void (*fn)(const Communication *, void *), void *ctx);
void commPrint(const Communication *r, void *unused);
void commStats(CommStore *s);
int  compareDTS(const char *d1, const char *d2);

#endif /* COMMUNICATION_H */

