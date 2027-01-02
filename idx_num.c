#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "index.h"

void idx1Init(Idx1Table *idx) {
    idx->cap = 64;
    idx->n = 0;
    idx->tab = malloc(idx->cap * sizeof(Idx1Entry));
}

void idx1Free(Idx1Table *idx) {
    free(idx->tab);
    idx->tab = NULL;
    idx->n = idx->cap = 0;
}

// saving Idx1Table to disk 
int idx1Save(const Idx1Table *idx, file *f) {
    if (!f) return 0;

    int total = idx->n;
    int pos = 0;
    int blkNum = 1;
    int currentNblk = getHeader(f, 1);

    while (pos < total) {
        Idx1Block B;
        memset(&B, 0, sizeof(Idx1Block));

        int count = 0;
        while (count < IDX1_MAX_PER_BLK && pos < total) {
            B.tab[count++] = idx->tab[pos++];
        }
        B.n = count;

        /* Si le bloc depasse le nombre actuel de blocs, on l'alloue */
        if (blkNum > currentNblk) {
            blkNum = allocBlock(f);
            if (blkNum == -1) return 0;
            currentNblk = blkNum;
        }

        if (!writeBlock(f, blkNum, &B)) return 0;
        blkNum++;
    }

    setHeader(f, 1, blkNum - 1); /* nombre de blocs utilises (nblk) */
    setHeader(f, 2, total);      /* nombre total d'entrees (nrec) */
    return 1;
}

/* Chargement de Idx1Table depuis le disque via la Machine Abstraite (blocs 1..nblk) */
int idx1Load(Idx1Table *idx, file *f) {
    if (!f) return 0;

    int nbBlk = getHeader(f, 1);
    int total = getHeader(f, 2);
    if (total <= 0 || nbBlk <= 0) {
        idx->n = 0;
        return 1;
    }

    if (total > idx->cap) {
        idx->cap = total + 32;
        idx->tab = realloc(idx->tab, idx->cap * sizeof(Idx1Entry));
    }

    int pos = 0;
    for (int b = 1; b <= nbBlk && pos < total; b++) {
        Idx1Block B;
        if (!readBlock(f, b, &B)) return 0;

        for (int i = 0; i < B.n && pos < total; i++) {
            idx->tab[pos++] = B.tab[i];
        }
    }

    idx->n = pos;
    return 1;
}

/* Recherche dichotomique : premier bloc dont maxKey >= phone */
int idx1FindBlock(const Idx1Table *idx, const char *phone) {
    if (idx->n == 0) return -1;
    int lo = 0, hi = idx->n - 1;
    int ans = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (strcmp(idx->tab[mid].key, phone) >= 0) {
            ans = mid;
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    return (ans != -1) ? idx->tab[ans].blk : idx->tab[idx->n - 1].blk;
}

/* Insere un nouveau bloc ou met a jour sa cle max en gardant le tableau trie */
void idx1InsertOrUpdate(Idx1Table *idx, const char *key, int blk) {
    idx1RemoveBlock(idx, blk);

    if (idx->n == idx->cap) {
        idx->cap *= 2;
        idx->tab = realloc(idx->tab, idx->cap * sizeof(Idx1Entry));
    }

    int pos = idx->n;
    while (pos > 0 && strcmp(idx->tab[pos - 1].key, key) > 0) {
        idx->tab[pos] = idx->tab[pos - 1];
        pos--;
    }
    strncpy(idx->tab[pos].key, key, PHONE_LEN - 1);
    idx->tab[pos].key[PHONE_LEN - 1] = '\0';
    idx->tab[pos].blk = blk;
    idx->n++;
}

/* Supprime l'entree associee au bloc 'blk' */
void idx1RemoveBlock(Idx1Table *idx, int blk) {
    for (int i = 0; i < idx->n; i++) {
        if (idx->tab[i].blk == blk) {
            for (int j = i; j < idx->n - 1; j++)
                idx->tab[j] = idx->tab[j + 1];
            idx->n--;
            return;
        }
    }
}