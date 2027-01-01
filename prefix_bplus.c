#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "index.h"

#undef NO_BLK
#define NO_BLK 0

static int pbpGetRoot(file *f) {
    unsigned char buf[sizeof(PbpNode)] = {0};
    if (!readBlock(f, IDX_META_BLOCK, buf))
        return NO_BLK;
    IndexHeader h;
    memcpy(&h, buf, sizeof(h));
    return h.root;
}

static void pbpSetRoot(file *f, int root) {
    unsigned char buf[sizeof(PbpNode)] = {0};
    IndexHeader h = { NO_BLK, NO_BLK };
    if (readBlock(f, IDX_META_BLOCK, buf))
        memcpy(&h, buf, sizeof(h));
    h.root = root;
    memcpy(buf, &h, sizeof(h));
    writeBlock(f, IDX_META_BLOCK, buf);
}

static int pbpKeyCmp(const char *name, const char *phone, const PbpEntry *e) {
    int c = strcmp(name, e->name);
    if (c != 0)
        return c;
    return strcmp(phone, e->phone);
}


static void shortestPrefix(const char *left, const char *right, char *out) {
    int i = 0;
    while (left[i] != '\0' && right[i] != '\0' && left[i] == right[i]) {
        out[i] = right[i];
        i++;
    }
    /* On ajoute le premier caractère qui différencie right de left */
    if (right[i] != '\0' && i < NAME_LEN - 1) {
        out[i] = right[i];
        i++;
    }
    out[i] = '\0';
}


static int pbpSepCmp(const char *name, const char *sep) {
    return strcmp(name, sep);
}


static void makeSep(const PbpEntry *leftMax, const PbpEntry *rightMin, PbpSep *out) {
    if (strcmp(leftMax->name, rightMin->name) == 0) {
        strncpy(out->prefix, rightMin->name, NAME_LEN - 1);
        out->prefix[NAME_LEN - 1] = '\0';
    } else {
        shortestPrefix(leftMax->name, rightMin->name, out->prefix);
    }  
}


int pbpOpen(file *f, const char *name, int reset) {
    if (f == NULL || name == NULL)
        return 0;

    if (!reset) {
        FILE *probe = fopen(name, "rb");
        if (probe != NULL) {
            fclose(probe);
            if (!open(f, name, 'E', (int)sizeof(PbpNode)))
                return 0;
            if (getHeader(f, 1) < IDX_META_BLOCK) {
                close(f);
                return 0;
            }
            return 1;
        }
    }

    if (!open(f, name, 'N', (int)sizeof(PbpNode)))
        return 0;
    if (allocBlock(f) != IDX_META_BLOCK) {
        close(f);
        return 0;
    }

    IndexHeader h = { NO_BLK, NO_BLK };
    unsigned char buf[sizeof(PbpNode)] = {0};
    memcpy(buf, &h, sizeof(h));
    if (!writeBlock(f, IDX_META_BLOCK, buf)) {
        close(f);
        return 0;
    }
    return 1;
}


void pbpNodeRead(file *f, int b, PbpNode *x) {
    if (!readBlock(f, b, x)) {
        fprintf(stderr, "Erreur readBlock (bloc %d)\n", b);
    }
}


void pbpNodeWrite(file *f, int b, const PbpNode *x) {
    if (!writeBlock(f, b, x)) {
        fprintf(stderr, "Erreur writeBlock (bloc %d)\n", b);
    }
}


int pbpNodeAlloc(file *f) {
    return allocBlock(f);
}

void pbpNodeFree(file *f, int b) {
    (void)f;
    (void)b;
}


static int pbpFindLeaf(file *f, const char *name, PbpNode *out) {
    int b = pbpGetRoot(f);
    if (b == NO_BLK)
        return NO_BLK;

    while (1) {
        pbpNodeRead(f, b, out);
        if (out->leaf)
            return b;

        int i = 0;
        while (i < out->n && pbpSepCmp(name, out->sep[i].prefix) > 0)
            i++;

        b = out->child[i];
    }
}


int pbpFind(file *f, const char *name, const char *phone, PbpEntry *out) {
    PbpNode leaf;
    if (pbpFindLeaf(f, name, &leaf) == NO_BLK)
        return 0;

    while (1) {
        for (int i = 0; i < leaf.n; i++) {
            int c = pbpKeyCmp(name, phone, &leaf.e[i]);
            if (c == 0) {
                if (out != NULL)
                    *out = leaf.e[i];
                return 1;
            }
            if (c < 0)
                return 0; // La valeur n'existe pas et sa position serait avant la valeur actuelle
        }

        if (leaf.next == NO_BLK)
            return 0;
        pbpNodeRead(f, leaf.next, &leaf);
    }
}


void pbpScan(file *f, const char *name, PbpVisit v, void *ctx) {
    PbpNode leaf;
    int b = pbpFindLeaf(f, name, &leaf);
    if (b == NO_BLK)
        return;

    while (b != NO_BLK) {
        for (int i = 0; i < leaf.n; i++) {
            int c = strcmp(leaf.e[i].name, name);
            if (c < 0)
                continue;
            if (c > 0)
                return; // On a dépassé ce nom
            if (v != NULL)
                v(&leaf.e[i], ctx);
        }

        b = leaf.next;
        if (b != NO_BLK)
            pbpNodeRead(f, b, &leaf);
    }
}


int pbpUpdate(file *f, const char *name, const char *phone, int blk, int slot) {
    PbpNode leaf;
    int b = pbpFindLeaf(f, name, &leaf);
    if (b == NO_BLK)
        return 0;

    while (b != NO_BLK) {
        for (int i = 0; i < leaf.n; i++) {
            int c = pbpKeyCmp(name, phone, &leaf.e[i]);
            if (c == 0) {
                leaf.e[i].blk  = blk;
                leaf.e[i].slot = slot;
                pbpNodeWrite(f, b, &leaf);
                return 1;
            }
            if (c < 0)
                return 0; // entry does not exist and its position would be before the current entry
        }

        b = leaf.next;
        if (b != NO_BLK)
            pbpNodeRead(f, b, &leaf);
    }

    return 0;
}


static int pbpInsertRec(file *f, int b, const PbpEntry *item, PbpSep *upSep, int *upRight, int *inserted) {
    PbpNode node;
    pbpNodeRead(f, b, &node);

    // leaf
    if (node.leaf) {
        //find the position
        int pos = 0;
        while (pos < node.n && pbpKeyCmp(item->name, item->phone, &node.e[pos]) > 0)
            pos++;

        if (pos < node.n && pbpKeyCmp(item->name, item->phone, &node.e[pos]) == 0) {
            *inserted = 0;
            return 0;
        }

        *inserted = 1;

        // there is space in the leaf node
        if (node.n < PBP_MAX) {
            for (int i = node.n; i > pos; i--)
                node.e[i] = node.e[i - 1];
            node.e[pos] = *item;
            node.n++;
            pbpNodeWrite(f, b, &node);
            return 0;
        }

        // there is no place (split)
        PbpEntry tmp[PBP_MAX + 1];
        for (int i = 0; i < pos; i++)
            tmp[i] = node.e[i];
        tmp[pos] = *item;
        for (int i = pos; i < node.n; i++)
            tmp[i + 1] = node.e[i];

        int total = PBP_MAX + 1;
        int mid = total / 2; 

        int rightBlk = pbpNodeAlloc(f);
        PbpNode right;
        memset(&right, 0, sizeof(right));
        right.leaf = 1;
        right.next = node.next;

        //fill the left node
        node.n = mid;
        for (int i = 0; i < mid; i++)
            node.e[i] = tmp[i];
        node.next = rightBlk;

        //fill the right node
        right.n = total - mid;
        for (int i = 0; i < right.n; i++)
            right.e[i] = tmp[mid + i];

        //save the two blocks
        pbpNodeWrite(f, b, &node);
        pbpNodeWrite(f, rightBlk, &right);

        //calculate the separator to be pushed up
        makeSep(&node.e[node.n - 1], &right.e[0], upSep);
        

        *upRight = rightBlk;
        return 1;
    }

    // noeud interne
    int i = 0;
    while (i < node.n && pbpSepCmp(item->name, node.sep[i].prefix) > 0)
        i++;

    PbpSep childSep;
    int childRight = NO_BLK;
    int split = pbpInsertRec(f, node.child[i], item, &childSep, &childRight, inserted); // recursive call
    if (!split)
        return 0;

    // there is space in the internal node
    if (node.n < PBP_MAX) {
        for (int j = node.n; j > i; j--) {
            node.sep[j] = node.sep[j - 1];
            node.child[j + 1] = node.child[j];
        }
        node.sep[i] = childSep;
        node.child[i + 1] = childRight;
        node.n++;
        pbpNodeWrite(f, b, &node);
        return 0;
    }

    // there is no place in the internal node (split)
    PbpSep tmpSep[PBP_MAX + 1];
    int    tmpChild[PBP_MAX + 2];

    for (int j = 0; j < i; j++)
        tmpSep[j] = node.sep[j];
    tmpSep[i] = childSep;
    for (int j = i; j < node.n; j++)
        tmpSep[j + 1] = node.sep[j];

    for (int j = 0; j <= i; j++)
        tmpChild[j] = node.child[j];
    tmpChild[i + 1] = childRight;
    for (int j = i + 1; j <= node.n; j++)
        tmpChild[j + 1] = node.child[j];

    int totalSep = PBP_MAX + 1;
    int mid = totalSep / 2; 
    int rightBlk = pbpNodeAlloc(f);
    PbpNode right;
    memset(&right, 0, sizeof(right));
    right.leaf = 0;

    //fill the left node
    node.n = mid;
    for (int j = 0; j < mid; j++)
        node.sep[j] = tmpSep[j];
    for (int j = 0; j <= mid; j++)
        node.child[j] = tmpChild[j];

    //fill the right node
    right.n = totalSep - mid - 1;
    for (int j = 0; j < right.n; j++)
        right.sep[j] = tmpSep[mid + 1 + j];
    for (int j = 0; j <= right.n; j++)
        right.child[j] = tmpChild[mid + 1 + j];

    pbpNodeWrite(f, b, &node);
    pbpNodeWrite(f, rightBlk, &right);

    // give the separator to be pushed up to the parent
    *upSep = tmpSep[mid];
    *upRight = rightBlk;
    return 1;
}


int pbpInsert(file *f, const char *name, const char *phone, int blk, int slot) {
    PbpEntry item;
    memset(&item, 0, sizeof(item));
    strncpy(item.name,  name,  NAME_LEN  - 1);
    strncpy(item.phone, phone, PHONE_LEN - 1);
    item.blk  = blk;
    item.slot = slot;

    int root = pbpGetRoot(f);

    // empty tree
    if (root == NO_BLK) {
        int b = pbpNodeAlloc(f);
        PbpNode leaf;
        memset(&leaf, 0, sizeof(leaf));
        leaf.leaf = 1;
        leaf.n = 1;
        leaf.next = NO_BLK;
        leaf.e[0] = item;
        pbpNodeWrite(f, b, &leaf);
        pbpSetRoot(f, b);
        return 1;
    }

    PbpSep upSep;
    int upRight = NO_BLK;
    int inserted = 0;
    int split = pbpInsertRec(f, root, &item, &upSep, &upRight, &inserted);

    // if there is a split at the root we need to create a new root
    if (split) {
        int newRoot = pbpNodeAlloc(f);
        PbpNode r;
        memset(&r, 0, sizeof(r));
        r.leaf = 0;
        r.n = 1;
        r.sep[0] = upSep;
        r.child[0] = root;

        r.child[1] = upRight;
        pbpNodeWrite(f, newRoot, &r);
        pbpSetRoot(f, newRoot);
    }
    return inserted;
}


int pbpDelete(file *f, const char *name, const char *phone) {
    int root = pbpGetRoot(f);
    if (root == NO_BLK)
        return 0;

    // get to the leaf with saving the path to the root
    int path[64];
    int pathIdx[64];
    int depth = 0;

    int b = root;
    PbpNode P;
    while (1) {
        pbpNodeRead(f, b, &P);
        if (P.leaf)
            break;

        int i = 0;
        while (i < P.n && pbpSepCmp(name, P.sep[i].prefix) > 0)
            i++;

        path[depth] = b;
        pathIdx[depth] = i;
        depth++;
        b = P.child[i];
    }

    // find the entry in the leaf node (follow next leaf if homonyms span across leaves)
    int pos = -1;
    while (1) {
        for (int i = 0; i < P.n; i++) {
            int c = pbpKeyCmp(name, phone, &P.e[i]);
            if (c == 0) {
                pos = i;
                break;
            }
            if (c < 0)
                return 0; // doesn't exist
        }
        if (pos != -1)
            break;

        // If homonyms continue in the next leaf, move right
        if (P.next != NO_BLK && P.n > 0 && strcmp(P.e[P.n - 1].name, name) == 0) {
            b = P.next;
            pbpNodeRead(f, b, &P);
            if (depth > 0)
                pathIdx[depth - 1]++; // keep parent child index in sync for rebalancing
        } else {
            return 0;
        }
    }

    // delete the entry from the leaf node
    for (int i = pos; i < P.n - 1; i++)
        P.e[i] = P.e[i + 1];
    P.n--;
    pbpNodeWrite(f, b, &P);

    //the leaf is the root
    if (depth == 0) {
        if (P.n == 0) {
            pbpNodeFree(f, b);
            pbpSetRoot(f, NO_BLK); /* Arbre devenu vide */
        }
        return 1;
    }

    //the leaf contains enough entries, no need to rebalance
    if (P.n >= PBP_MIN)
        return 1;

    // the leaf is underflowing we need to rebalance or merge with a sibling
    depth--;
    int parentBlk = path[depth];
    int idx = pathIdx[depth];
    PbpNode parent;
    pbpNodeRead(f, parentBlk, &parent);

    // get an entry from the left sibling if possible
    if (idx > 0) {
        int leftBlk = parent.child[idx - 1];
        PbpNode left;
        pbpNodeRead(f, leftBlk, &left);

        if (left.n > PBP_MIN) {
            
            for (int i = P.n; i > 0; i--)
                P.e[i] = P.e[i - 1];
            P.e[0] = left.e[left.n - 1];
            P.n++;
            left.n--;

            makeSep(&left.e[left.n - 1], &P.e[0], &parent.sep[idx - 1]);
            
            pbpNodeWrite(f, leftBlk, &left);
            pbpNodeWrite(f, b, &P);
            pbpNodeWrite(f, parentBlk, &parent);
            return 1;
        }
    }

    // get an entry from the right sibling if possible
    if (idx < parent.n) {
        int rightBlk = parent.child[idx + 1];
        PbpNode right;
        pbpNodeRead(f, rightBlk, &right);

        if (right.n > PBP_MIN) {
            P.e[P.n] = right.e[0];
            P.n++;

            for (int i = 0; i < right.n - 1; i++)
                right.e[i] = right.e[i + 1];
            right.n--;

            makeSep(&P.e[P.n - 1], &right.e[0], &parent.sep[idx]);

            pbpNodeWrite(f, b, &P);
            pbpNodeWrite(f, rightBlk, &right);
            pbpNodeWrite(f, parentBlk, &parent);
            return 1;
        }
    }

    // we can't borrow from siblings, we need to merge with a sibling
    int mergeIdx; // Index of the separator to remove in parent 
    if (idx > 0) {
        int leftBlk = parent.child[idx - 1];
        PbpNode left;
        pbpNodeRead(f, leftBlk, &left);

        for (int i = 0; i < P.n; i++)
            left.e[left.n + i] = P.e[i];
        left.n += P.n;
        left.next = P.next; 

        pbpNodeWrite(f, leftBlk, &left);
        pbpNodeFree(f, b);
        mergeIdx = idx - 1;
    } else {
        int rightBlk = parent.child[idx + 1];
        PbpNode right;
        pbpNodeRead(f, rightBlk, &right);

        for (int i = 0; i < right.n; i++)
            P.e[P.n + i] = right.e[i];
        P.n += right.n;
        P.next = right.next;

        pbpNodeWrite(f, b, &P);
        pbpNodeFree(f, rightBlk);
        mergeIdx = idx;
    }

    while (1) {
        for (int i = mergeIdx; i < parent.n - 1; i++)
            parent.sep[i] = parent.sep[i + 1];
        for (int i = mergeIdx + 1; i < parent.n; i++)
            parent.child[i] = parent.child[i + 1];
        parent.n--;

        //if parent is the root
        if (depth == 0) {
            if (parent.n == 0) {
                /* L'unique fils restant devient la nouvelle racine */
                pbpSetRoot(f, parent.child[0]);
                pbpNodeFree(f, parentBlk);
            } else {
                pbpNodeWrite(f, parentBlk, &parent);
            }
            return 1;
        }

            //the parent contains enough entries, no need to rebalance
            if (parent.n >= PBP_MIN) {
            pbpNodeWrite(f, parentBlk, &parent);
            return 1;
        }

        // rebalance or merge with a parent
        pbpNodeWrite(f, parentBlk, &parent);

        int childBlk = parentBlk;
        PbpNode child = parent;

        depth--;
        parentBlk = path[depth];
        idx = pathIdx[depth];
        pbpNodeRead(f, parentBlk, &parent);

        // get an entry from the left sibling if possible
        if (idx > 0) {
            int leftBlk = parent.child[idx - 1];
            PbpNode left;
            pbpNodeRead(f, leftBlk, &left);

            if (left.n > PBP_MIN) {
                for (int i = child.n; i > 0; i--) {
                    child.sep[i] = child.sep[i - 1];
                    child.child[i + 1] = child.child[i];
                }
                child.child[1] = child.child[0];
                child.sep[0] = parent.sep[idx - 1];
                child.child[0] = left.child[left.n];
                child.n++;

                parent.sep[idx - 1] = left.sep[left.n - 1];
                left.n--;

                pbpNodeWrite(f, leftBlk, &left);
                pbpNodeWrite(f, childBlk, &child);
                pbpNodeWrite(f, parentBlk, &parent);
                return 1;
            }
        }

        // get an entry from the right sibling if possible
        if (idx < parent.n) {
            int rightBlk = parent.child[idx + 1];
            PbpNode right;
            pbpNodeRead(f, rightBlk, &right);

            if (right.n > PBP_MIN) {
                child.sep[child.n] = parent.sep[idx];
                child.child[child.n + 1] = right.child[0];
                child.n++;

                parent.sep[idx] = right.sep[0];
                for (int i = 0; i < right.n - 1; i++)
                    right.sep[i] = right.sep[i + 1];
                for (int i = 0; i < right.n; i++)
                    right.child[i] = right.child[i + 1];
                right.n--;

                pbpNodeWrite(f, childBlk, &child);
                pbpNodeWrite(f, rightBlk, &right);
                pbpNodeWrite(f, parentBlk, &parent);
                return 1;
            }
        }

        // Fusion interne
        if (idx > 0) {
            int leftBlk = parent.child[idx - 1];
            PbpNode left;
            pbpNodeRead(f, leftBlk, &left);

            left.sep[left.n] = parent.sep[idx - 1];
            left.n++;
            for (int i = 0; i < child.n; i++) {
                left.sep[left.n + i] = child.sep[i];
                left.child[left.n + i] = child.child[i];
            }
            left.child[left.n + child.n] = child.child[child.n];
            left.n += child.n;

            pbpNodeWrite(f, leftBlk, &left);
            pbpNodeFree(f, childBlk);
            mergeIdx = idx - 1;
        } else {
            int rightBlk = parent.child[idx + 1];
            PbpNode right;
            pbpNodeRead(f, rightBlk, &right);

            child.sep[child.n] = parent.sep[idx];
            child.n++;
            for (int i = 0; i < right.n; i++) {
                child.sep[child.n + i] = right.sep[i];
                child.child[child.n + i] = right.child[i];
            }
            child.child[child.n + right.n] = right.child[right.n];
            child.n += right.n;

            pbpNodeWrite(f, childBlk, &child);
            pbpNodeFree(f, rightBlk);
            mergeIdx = idx;
        }
    }
}