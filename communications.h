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

int  commOpen(file *data, file *idx, int *nextID, int reset);
void commClose(file *data, file *idx);

// TnOF + Index operations 

int  commStart(file *data, file *idx, int *nextID, const char *phone, const char *start);
int  commFinish(file *data, int comID, const char *end, char status);
int  commPurge(file *data, file *idx, const char *cutoff);
void commBulkLoad(file *data, file *idx, int *nextID, int n, char phones[][PHONE_LEN], int nphones);

// Search, traversal, display & stats

int  commSearchByID(file *data, int comID, int *blkOut, int *posOut, Communication *recOut);
void commTraverse(file *data, void (*fn)(const Communication *, void *), void *ctx);
void commPrint(const Communication *r, void *unused);
void commStats(file *data);
int  compareDTS(const char *d1, const char *d2);

#endif 

