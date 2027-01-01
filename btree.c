/*
 - btree.c :  Non-clustering B-tree index on phoneNum.
 - Key   : (phone, sub = comID). The same phone appears many times, and comID
           makes each key unique.
 - Value : (blk, slot), the position of the record in the data file.
 - Minimum degree BT_DEG = 3: at most BT_MAX = 5 keys per node, and at least
 - BT_MIN = 2 in every node except the root.
 - Insertion and deletion work in one top-down pass (no parent pointers).
 */

#include <string.h>
#include "index.h"

#ifndef NB_BLOCK
#define NB_BLOCK 0
#endif

static int lowerBound(const Node *x, const char *phone, long long sub)
{
    int i = 0;
    while (i < x->n && keyCmp(phone, sub, &x->e[i]) > 0)
        i++;
    return i;
}

static int matches(const Node *x, int i, const char *phone, long long sub)
{
    return i < x->n && keyCmp(phone, sub, &x->e[i]) == 0;
}

static int splitChild(file *f, int pospn, Node *pn, int i, int possc, Node *sc, Node *rc)
{
    int dposrc = nodeAlloc(f);
    int j;

    memset(rc, 0, sizeof *rc);
    rc->leaf = sc->leaf;
    rc->n = BT_DEG - 1;

    for (j = 0; j < BT_DEG - 1; j++)    //coppying the right half of the keys  
        rc->e[j] = sc->e[j + BT_DEG];
    if (!sc->leaf)     // copying the right half of the children from the full child node to the new right child node
        for (j = 0; j < BT_DEG; j++)
            rc->child[j] = sc->child[j + BT_DEG];
    sc->n = BT_DEG - 1;

    for (j = pn->n; j > i; j--) {  //making space in the parent 
        pn->e[j] = pn->e[j - 1];
        pn->child[j + 1] = pn->child[j];
    }
    pn->e[i] = sc->e[BT_DEG - 1];
    pn->child[i + 1] = dposrc;
    pn->n++;

    nodeWrite(f, possc, sc);
    nodeWrite(f, dposrc, rc);
    nodeWrite(f, pospn, pn);
    return dposrc;
}

static void mergeChildren(file *f, int pospn, Node *pn, int i, int poslc, Node *lc, int posrc, const Node *rc)
{
    int j;

    lc->e[lc->n] = pn->e[i];
    for (j = 0; j < rc->n; j++)
        lc->e[lc->n + 1 + j] = rc->e[j];
    if (!lc->leaf)
        for (j = 0; j <= rc->n; j++)
            lc->child[lc->n + 1 + j] = rc->child[j];
    lc->n += 1 + rc->n;

    for (j = i; j < pn->n - 1; j++) {
        pn->e[j] = pn->e[j + 1];
        pn->child[j + 1] = pn->child[j + 2];
    }
    pn->n--;

    nodeWrite(f, poslc, lc);
    nodeFree(f, posrc);

    if (pn->n == 0) {
        idxSetRoot(f, poslc);
        nodeFree(f, pospn);
    } else {
        nodeWrite(f, pospn, pn);
    }
}

static int fillChild(file *f, int pospn, Node *pn, int i, int posc, Node *c)
{
    Node left, right;
    int pl = NB_BLOCK, pr = NB_BLOCK;
    int j;

    if (i > 0) {
        pl = pn->child[i - 1];
        nodeRead(f, pl, &left);

        if (left.n > BT_MIN) {              /* borrow from the left */
            for (j = c->n; j > 0; j--)
                c->e[j] = c->e[j - 1];
            if (!c->leaf) {
                for (j = c->n + 1; j > 0; j--)
                    c->child[j] = c->child[j - 1];
                c->child[0] = left.child[left.n];
            }
            c->e[0] = pn->e[i - 1];
            c->n++;
            pn->e[i - 1] = left.e[left.n - 1];
            left.n--;

            nodeWrite(f, pl, &left);
            nodeWrite(f, posc, c);
            nodeWrite(f, pospn, pn);
            return posc;
        }
    }

    if (i < pn->n) {
        pr = pn->child[i + 1];
        nodeRead(f, pr, &right);

        if (right.n > BT_MIN) {             /* borrow from the right */
            c->e[c->n] = pn->e[i];
            if (!c->leaf)
                c->child[c->n + 1] = right.child[0];
            c->n++;
            pn->e[i] = right.e[0];

            for (j = 0; j < right.n - 1; j++)
                right.e[j] = right.e[j + 1];
            if (!right.leaf)
                for (j = 0; j < right.n; j++)
                    right.child[j] = right.child[j + 1];
            right.n--;

            nodeWrite(f, pr, &right);
            nodeWrite(f, posc, c);
            nodeWrite(f, pospn, pn);
            return posc;
        }

        mergeChildren(f, pospn, pn, i, posc, c, pr, &right);
        return posc;
    }

    /* y is the last child: merge it into its left sibling */
    mergeChildren(f, pospn, pn, i - 1, pl, &left, posc, c);
    *c = left;
    return pl;
}

/*
  Removes and returns the largest (wantMax) or smallest entry of the subtree
  rooted at cur (block addcur). cur must have more than BT_MIN keys.
 */
static Entry popExtreme(file *f, int addcur, Node cur, int wantMax)
{
    while (!cur.leaf) {
        int i = wantMax ? cur.n : 0;
        int c = cur.child[i];
        Node y;

        nodeRead(f, c, &y);
        if (y.n == BT_MIN)
            c = fillChild(f, addcur, &cur, i, c, &y);
        addcur = c;
        cur = y;
    }

    int pos = wantMax ? cur.n - 1 : 0;
    Entry out = cur.e[pos];

    for (int j = pos; j < cur.n - 1; j++)
        cur.e[j] = cur.e[j + 1];
    cur.n--;
    nodeWrite(f, addcur, &cur);
    return out;
}

//Top-down insertion 
void btInsert(file *f, Entry k)
{
    int cursm = idxGetRoot(f);
    Node cur = {0};

    if (cursm == NB_BLOCK) {  // empty tree: allocating root and writing the first key
        cursm = nodeAlloc(f);
        cur.leaf = 1;
        cur.n = 1;
        cur.e[0] = k;
        nodeWrite(f, cursm, &cur);
        idxSetRoot(f, cursm);
        return;
    }

    nodeRead(f, cursm, &cur);

    if (cur.n == BT_MAX) {            // full root: yzid L height
        Node nr = {0}, nrc;
        int nrpos = nodeAlloc(f);

        nr.child[0] = cursm;
        splitChild(f, nrpos, &nr, 0, cursm, &cur, &nrc);
        idxSetRoot(f, nrpos);
        cursm = nrpos;
        cur = nr;
    }

    for (;;) {   // infinite loop: we always go down to a leaf, and insert there
        int i = lowerBound(&cur, k.phone, k.sub);

        if (matches(&cur, i, k.phone, k.sub)) {  //checking for existing key
            cur.e[i] = k;
            nodeWrite(f, cursm, &cur);
            return;
        }

        if (cur.leaf) {
            for (int j = cur.n; j > i; j--)
                cur.e[j] = cur.e[j - 1];
            cur.e[i] = k;
            cur.n++;
            nodeWrite(f, cursm, &cur);
            return;
        }

        int c = cur.child[i];
        Node y;
        nodeRead(f, c, &y);

        if (y.n == BT_MAX) {        // split before going down
            Node z;
            int pz = splitChild(f, cursm, &cur, i, c, &y, &z);
            int cmp = keyCmp(k.phone, k.sub, &cur.e[i]);

            if (cmp == 0) {         /* the median that moved up is k */
                cur.e[i] = k;
                nodeWrite(f, cursm, &cur);
                return;
            }
            if (cmp > 0) {
                c = pz;
                y = z;
            }
        }

        cursm = c;
        cur = y;
    }
}





