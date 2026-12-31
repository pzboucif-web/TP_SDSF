#ifndef STATIONS_H
#define STATIONS_H

#include <stdio.h>
#include <stdlib.h>
#include "abstract_machine.h"


#define DEFAULT_LOAD 0.75
#define MAX_ST 20 // Maximum number of stations per block
typedef struct {
    int stID;
    int posX;
    int posY;
    int coverageRadius;
    int maxcapacity;
} Station;

typedef struct {
    Station tab[MAX_ST];
    int erased[MAX_ST]; // 0 = active, 1 = logically deleted
    int nbStations;     // Number of used slots in this block including erased ones
} StationBlock;

//TOF operations

int searchStation(file *F, int stID, int *blockNum, int *pos);
void bulkLoadStations(file *F, Station arr[], int n, double loadFactor);
int insertStation(file *F, Station s);
int updateStation(file *F, Station s);
int deleteStation(file *F, int stID);

// Additional functions
void displayAllStations(file *F); // display all active stations
void displayStationInfo(file *F); // display file characteristics (nbBlocks, active/erased counts, load factor)

#endif // STATIONS_H