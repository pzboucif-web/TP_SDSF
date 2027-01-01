#include "abstract_machine.h"
#include <string.h>

// Definition and initialization of the global I/O counters
int nbReads = 0;
int nbWrites = 0;

void resetIOCounters(void) {
    nbReads = 0;
    nbWrites = 0;
}

void printIOCounters(const char *operationName) {
    printf("[I/O Cost - %s] readBlock: %d | writeBlock: %d | Total: %d\n",
           operationName, nbReads, nbWrites, nbReads + nbWrites);
}

// mode: 'N' (new file), 'E' (existing file)
void open(file *F, const char *filename, char mode, int blockSize) {
    F->blockSize = blockSize;

    if (mode == 'N' || mode == 'n') {
        F->fp = fopen(filename, "wb+");
        if (F->fp != NULL) {
            F->header.nblk = 0;
            F->header.nrec = 0;
            fwrite(&(F->header), sizeof(TypeHeader), 1, F->fp);
            fflush(F->fp);
        }
    } else if (mode == 'E' || mode == 'e') {
        F->fp = fopen(filename, "rb+");
        if (F->fp != NULL) {
            fseek(F->fp, 0, SEEK_SET);
            fread(&(F->header), sizeof(TypeHeader), 1, F->fp);
        }
    } else {
        F->fp = NULL;
    }
}

void close(file *F) {
    if (F->fp != NULL) {
        fseek(F->fp, 0, SEEK_SET);
        fwrite(&(F->header), sizeof(TypeHeader), 1, F->fp);
        fclose(F->fp);
        F->fp = NULL;
    }
}

// Block numbering starts at 1: blocks 1, 2, ..., n
void readBlock(file *F, int i, void *buf) {
    if (F->fp != NULL && i >= 1 && i <= F->header.nblk) {
        long offset = sizeof(TypeHeader) + (long)(i - 1) * F->blockSize;
        fseek(F->fp, offset, SEEK_SET);
        fread(buf, F->blockSize, 1, F->fp);
        nbReads++; // Count physical read
    }
}

void writeBlock(file *F, int i, const void *buf) {
    if (F->fp != NULL && i >= 1) {
        long offset = sizeof(TypeHeader) + (long)(i - 1) * F->blockSize;
        fseek(F->fp, offset, SEEK_SET);
        fwrite(buf, F->blockSize, 1, F->fp);
        fflush(F->fp);
        nbWrites++; // Count physical write
    }
}

// i = 1 -> nblk, i = 2 -> nrec
int getHeader(file  *F, int i) {
    if (i == 1) return F->header.nblk;
    if (i == 2) return F->header.nrec;
    return -1;
}

void setHeader(file *F, int i, int v) {
    if (i == 1) F->header.nblk = v;
    else if (i == 2) F->header.nrec = v;
}

int allocBlock(file *F) {
    int newBlockNum = F->header.nblk + 1;
    F->header.nblk = newBlockNum;

    unsigned char *emptyBuf = (unsigned char *)calloc(1, F->blockSize);
    writeBlock(F, newBlockNum, emptyBuf); // writeBlock increments nbWrites automatically
    free(emptyBuf);
    nbWrites--; // Decrement because allocBlock should not count as a write operation

    return newBlockNum;
}