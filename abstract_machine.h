#ifndef ABSTRACT_MACHINE_H
#define ABSTRACT_MACHINE_H

#include <stdio.h>
#include <stdlib.h>

// Global I/O counters (visible from all other .c files that include this .h)
extern int nbReads;
extern int nbWrites;

// Header structure as defined in the course (nblk: number of blocks, nrec: number of records)
typedef struct {
    int nblk;
    int nrec;
} TypeHeader;

// Abstract file representation
typedef struct {
    FILE *fp;
    TypeHeader header;
    int blockSize;
} file;

// I/O counters management
void resetIOCounters(void);
void printIOCounters(const char *operationName);

// Abstract machine operations studied in the course
void open(file *F, const char *filename, char mode, int blockSize);
void close(file *F);
void readBlock(file *F, int i, void *buf);
void writeBlock(file *F, int i, const void *buf);
int getHeader(file *F, int i);
void setHeader(file *F, int i, int v);
int allocBlock(file *F);

#endif