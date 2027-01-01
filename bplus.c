#include <string.h>
#include "index.h"

#define NO_BLK 0

static int bpFindLeaf(file *f, const char *phone, long long sub, Node *out) {
    int b = idxGetRoot(f);
    if (b == NO_BLK)
        return NO_BLK;

    while (1) {
        nodeRead(f, b, out);
        if (out->leaf)
            return b;

        int i = 0;
        while (i < out->n && keyCmp(phone, sub, &out->e[i]) > 0)
            i++;
        b = out->child[i];
    }
}

int bpFind(file *f, const char *phone, long long sub, Entry *out) {
    Node leaf;
    if (bpFindLeaf(f, phone, sub, &leaf) == NO_BLK)
        return 0;

    for (int i = 0; i < leaf.n; i++) {
        int c = keyCmp(phone, sub, &leaf.e[i]);
        if (c == 0) {
            if (out != NULL)
                *out = leaf.e[i];
            return 1;
        }
        if (c < 0)
            break; // la valeur n'existe et sa position est avant la valeur actuelle
    }

    return 0;
}
