#include "stations.h"


int searchStation(file *F, int stID, int *blockNum, int *pos) {
    if (F == NULL || F->fp == NULL) {
        return -1; // File not open
    }

    int nbBlocks = getHeader(F, 1);
    if (nbBlocks == 0) {
        *blockNum = 1; 
        *pos = 0;
        return 0;      // Empty file
    }

    StationBlock buf;
    int lowBlock = 1;
    int highBlock = nbBlocks;
    int midBlock;

    // Binary search across blocks
    while (lowBlock <= highBlock) {
        midBlock = (lowBlock + highBlock) / 2;
        readBlock(F, midBlock, &buf);

        if (stID < buf.tab[0].stID) {
            highBlock = midBlock - 1; // it is in previous blocks
        } else if (stID > buf.tab[buf.nbStations - 1].stID) {
            lowBlock = midBlock + 1;  // it is in later blocks
        } else {
            
           //Binary search inside 
            int low = 0;
            int high = buf.nbStations - 1;

            while (low <= high) {
                int mid = (low + high) / 2;

                if (buf.tab[mid].stID == stID) {
                    *blockNum = midBlock;
                    *pos = mid;
                    if (buf.erased[mid] == 0) {
                        return 1; // Found 
                    } else {
                        return 0; //logically deleted
                    }
                } else if (stID < buf.tab[mid].stID) {
                    high = mid - 1;
                } else {
                    low = mid + 1;
                }
            }

            // Absent inside this block -> insertion index is 'low'
            *blockNum = midBlock;
            *pos = low;
            return 0;
        }
    }

    if (lowBlock > nbBlocks) {
        // Larger than the very last key (buf already contains block nbBlocks)
        *blockNum = nbBlocks; // it place is in the last block
        *pos = buf.nbStations; //in the last position
    } else {
        // Smaller than block 1
        *blockNum = lowBlock; // it place is in the first block
        *pos = 0; //in the first position
    }

    return 0;
}

//////////////////////////////////////////////////////////////////////////////////

void bulkLoadStations(file *F, Station arr[], int n, double loadFactor) {
    if (F == NULL || F->fp == NULL || arr == NULL || n <= 0) {
        printf("Invalid parameters.\n");
        return;
    }
    if (loadFactor <= 0.0 || loadFactor > 1.0) {
        printf("Invalid load factor (must be in ]0, 1]).\n");
        return;
    }
    int maxStationsPerBlock = (int)(MAX_ST * loadFactor);
    if (maxStationsPerBlock < 1) {
        printf("Load factor too low (gives 0 stations per block).\n");
        return;
    }

    StationBlock buf = {0};
    int j = 0;

    for (int i = 0; i < n; i++) {
        buf.tab[j] = arr[i];
        buf.erased[j] = 0; // Mark as active
        j++;

        if (j == maxStationsPerBlock) {
            buf.nbStations = j;
            int blockNum = allocBlock(F);
            writeBlock(F, blockNum, &buf);
            j = 0; // Reset for next block
        }
    }

    // Write the last partial block if any stations remain
    if (j > 0) {
        buf.nbStations = j;
        int blockNum = allocBlock(F);
        writeBlock(F, blockNum, &buf);
    }

    setHeader(F, 2, n); // Update total active stations count
}

///////////////////////////////////////////////////////////////////////////////////

int insertStation(file *F, Station s) {
    if (F == NULL || F->fp == NULL) {
        return -1; // File not open
    }

    int nbBlocks = getHeader(F, 1);
    StationBlock buf = {0};

    // Case 1: Empty file
    if (nbBlocks == 0) {
        buf.tab[0] = s;
        buf.erased[0] = 0; // Mark as active
        buf.nbStations = 1;

        int newBlockNum = allocBlock(F);
        writeBlock(F, newBlockNum, &buf);
        setHeader(F, 2, 1);
        return 1; // Successfully inserted
    }

    // Case 2: Search for the key or its insertion position
    int blockNum, pos;
    int found = searchStation(F, s.stID, &blockNum, &pos);
    if (found == -1) {
        return -1;
    }
    if (found == 1) {
        return 0; // Station already exists and is active
    }

    // Case 3: Check for logical deletion reactivation and reuse buf if read
    int alreadyRead = 0;
    if (blockNum >= 1 && blockNum <= nbBlocks) {
        readBlock(F, blockNum, &buf);
        alreadyRead = 1;

        if (pos < buf.nbStations && buf.tab[pos].stID == s.stID && buf.erased[pos] == 1) {
            buf.erased[pos] = 0; // Reactivate logically deleted record
            buf.tab[pos] = s;    // Update station data
            writeBlock(F, blockNum, &buf);
            setHeader(F, 2, getHeader(F, 2) + 1);
            return 1; // Successfully reactivated
        }
    }

    // Case 4 (Part 5): Insert with intra-block and inter-block cascading shifts
    Station toInsert = s;
    int toInsertErased = 0;
    Station overflow;
    int overflowErased = 0;
    int inserted = 0;

    while (!inserted) {
        // Past the last block: allocate a new block and place the carried element at index 0
        if (blockNum > nbBlocks) {
            StationBlock newBuf = {0};
            newBuf.tab[0] = toInsert;
            newBuf.erased[0] = toInsertErased;
            newBuf.nbStations = 1;

            int newBlockNum = allocBlock(F);
            writeBlock(F, newBlockNum, &newBuf);
            inserted = 1;
            break;
        }

        if (!alreadyRead) {
            readBlock(F, blockNum, &buf);
        }
        alreadyRead = 0; // Ensure subsequent blocks are read normally

        // Key belongs right after a full block: move directly to next block index 0
        if (pos == MAX_ST) {
            blockNum++;
            pos = 0;
            continue;
        }

        if (buf.nbStations < MAX_ST) {
            // Room available: shift right inside the block and stop
            for (int i = buf.nbStations; i > pos; i--) {
                buf.tab[i] = buf.tab[i - 1];
                buf.erased[i] = buf.erased[i - 1];
            }
            buf.tab[pos] = toInsert;
            buf.erased[pos] = toInsertErased;
            buf.nbStations++;

            writeBlock(F, blockNum, &buf);
            inserted = 1;
        } else {
            // Block is full: save the last record (with its erased flag), shift right, and carry over
            overflow = buf.tab[MAX_ST - 1];
            overflowErased = buf.erased[MAX_ST - 1];

            for (int i = MAX_ST - 1; i > pos; i--) {
                buf.tab[i] = buf.tab[i - 1];
                buf.erased[i] = buf.erased[i - 1];
            }
            buf.tab[pos] = toInsert;
            buf.erased[pos] = toInsertErased;

            writeBlock(F, blockNum, &buf);

            // Prepare the displaced element for position 0 of the next block
            toInsert = overflow;
            toInsertErased = overflowErased;
            blockNum++;
            pos = 0;
        }
    }

    setHeader(F, 2, getHeader(F, 2) + 1);
    return 1; // Successfully inserted
}

///////////////////////////////////////////////////////////////////////////////////

int updateStation(file *F, Station s){
    if (F == NULL || F->fp == NULL) {
        return -1; // File not open
    }

    int blockNum, pos;
    int found = searchStation(F, s.stID, &blockNum, &pos);

    if (found == 1) {
        StationBlock buf;
        readBlock(F, blockNum, &buf);
        if (buf.tab[pos].stID == s.stID) {
            buf.tab[pos] = s;
            writeBlock(F, blockNum, &buf);
            return 1; // Successfully updated
        }
    }
    return 0; // Station not found 
}

//////////////////////////////////////////////////////////////////////////////////

int deleteStation(file *F, int stID){
    if (F == NULL || F->fp == NULL) {
        return -1; 
    }

    int blockNum, pos;
    int found = searchStation(F, stID, &blockNum, &pos);

    if (found == 1) {
        StationBlock buf;
        readBlock(F, blockNum, &buf);

        if (buf.erased[pos] == 1) {
            return 0; // Already logically deleted
        }

        buf.erased[pos] = 1; // Mark as logically deleted
        writeBlock(F, blockNum, &buf);

        setHeader(F, 2, getHeader(F, 2) - 1);
        return 1; // Successfully deleted

    } 
        return 0; // Station not found or already logically deleted
}

//////////////////////////////////////////////////////////////////////////////////

void displayAllStations(file *F) {
    if (F == NULL || F->fp == NULL) {
        printf("File not open.\n");
        return;
    }

    int nbBlocks = getHeader(F, 1);
    if (nbBlocks == 0) {
        printf("No stations to display.\n");
        return;
    }

    StationBlock buf;
    printf("Active Stations:\n");
    for (int i = 1; i <= nbBlocks; i++) {
        readBlock(F, i, &buf);
        printf("===Block %d:===\n", i);
        for (int j = 0; j < buf.nbStations; j++) {
            if (buf.erased[j] == 0) { // Only display active stations
                Station s = buf.tab[j];
                printf("[%d] ID: %d | Pos: (%d, %d) | Coverage radius: %d | MaxCapacity: %d\n", j, s.stID, s.posX, s.posY, s.coverageRadius, s.maxcapacity);
            }
        }
    }
}

//////////////////////////////////////////////////////////////////////////////////

void displayStationInfo(file *F) {
    if (F == NULL || F->fp == NULL) {
        printf("File not open.\n");
        return;
    }

    int nbBlocks = getHeader(F, 1);
    int nbActive = getHeader(F, 2);

    if (nbBlocks == 0) {
        printf("Stations file is empty (0 blocks, 0 active stations).\n");
        return;
    }

    StationBlock buf;
    int totalUsed = 0;
    int erasedCount = 0;

    for (int i = 1; i <= nbBlocks; i++) {
        readBlock(F, i, &buf);
        totalUsed += buf.nbStations;
        for (int j = 0; j < buf.nbStations; j++) {
            if (buf.erased[j] == 1) {
                erasedCount++;
            }
        }
    }

    int totalCapacity = nbBlocks * MAX_ST;
    double occupiedRate = (double)totalUsed / totalCapacity * 100.0;
    double activeRate = (double)nbActive / totalCapacity * 100.0;

    printf("=== Stations File Info ===\n");
    printf("Number of blocks     : %d\n", nbBlocks);
    printf("Active stations      : %d\n", nbActive);
    printf("Erased stations      : %d\n", erasedCount);
    printf("Total capacity       : %d slots\n", totalCapacity);
    printf("Occupied fill factor : %.2f%%\n", occupiedRate);
    printf("Active fill factor   : %.2f%%\n", activeRate);
}