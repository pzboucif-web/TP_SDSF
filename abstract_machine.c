#include "abstract_machine.h"
#include <string.h>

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
int open(file *F, const char *filename, char mode, int blockSize) {
    if (F == NULL || filename == NULL || blockSize <= 0)
        return 0;

    F->blockSize = blockSize;
    F->fp = NULL;

    if (mode == 'N' || mode == 'n') {
        F->fp = fopen(filename, "wb+");
        if (F->fp != NULL) {
            F->header.nblk = 0;
            F->header.nrec = 0;
            if (fwrite(&(F->header), sizeof(TypeHeader), 1, F->fp) != 1) {
                  fclose(F->fp);
                  F->fp = NULL;
                 return 0;
                }

            if (fflush(F->fp) != 0) {
            fclose(F->fp);
            F->fp = NULL;
            return 0;
                }
        return 1;
    }
    } else if (mode == 'E' || mode == 'e') {
        F->fp = fopen(filename, "rb+");
    if (F->fp == NULL)
            return 0;

        if (fread(&F->header, sizeof(TypeHeader),
                  1, F->fp) != 1) {

            fclose(F->fp);
            F->fp = NULL;
            return 0;
        }

        if (F->header.nblk < 0 || F->header.nrec < 0) {

            fclose(F->fp);
            F->fp = NULL;
            return 0;
        }

        return 1;
    }

    else {
        return 0;
    }
}

int close(file *F) {
    if (F == NULL || F->fp == NULL)
        return 0;

    int success = 1;
    if (fseek(F->fp, 0, SEEK_SET) != 0)
        success = 0;

    else {
        if (fwrite(&F->header, sizeof(TypeHeader), 1, F->fp) != 1)
            success = 0;
    }
    if (fflush(F->fp) != 0)
        success = 0;
    if (fclose(F->fp) != 0)
        success = 0;
    F->fp = NULL;
    return success;
}

// Block numbering starts at 1
int readBlock(file *F, int i, void *buf) {
    if (F == NULL || F->fp == NULL || buf == NULL)
        return 0;
    if (i < 1 || i > F->header.nblk)
        return 0;

    long offset = sizeof(TypeHeader) + (long)(i - 1) * F->blockSize;
    if (fseek(F->fp, offset, SEEK_SET) != 0)
        return 0;
    if (fread(buf, F->blockSize, 1, F->fp) != 1)
        return 0;
    nbReads++; 
    return 1;
}

int writeBlock(file *F, int i, const void *buf) {
    if (F == NULL || F->fp == NULL || buf == NULL)
        return 0;
    if (i < 1 || i > F->header.nblk)
        return 0;

    long offset = sizeof(TypeHeader) + (long)(i - 1) * F->blockSize;
    if (fseek(F->fp, offset, SEEK_SET) != 0)
        return 0;
    if (fwrite(buf, 1, F->blockSize, F->fp) != (size_t)F->blockSize)
        return 0;

    if (fflush(F->fp) != 0)
        return 0;
    nbWrites++; 
    return 1;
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
    if (F == NULL || F->fp == NULL)
        return -1;
    int newBlockNum = F->header.nblk + 1;

    unsigned char *emptyBuf = (unsigned char *)calloc(1, F->blockSize);
    if (emptyBuf == NULL)
        return -1;

    long offset = sizeof(TypeHeader) + (long)(newBlockNum - 1) * F->blockSize;
    if (fseek(F->fp, offset, SEEK_SET) != 0) {
        free(emptyBuf);
        return -1;
    }
    if (fwrite(emptyBuf, 1, F->blockSize, F->fp) != (size_t)F->blockSize) {
        free(emptyBuf);
        return -1;
    }
    if (fflush(F->fp) != 0) {
        free(emptyBuf);
        return -1;
    }

    free(emptyBuf);
    F->header.nblk = newBlockNum;
    nbWrites--; 
    return newBlockNum;
}