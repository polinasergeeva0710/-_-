#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "btree.h"

/* ─────────────────────────── node alloc ─────────────────────────── */

static BTreeNode *newNode(int is_leaf) {
    BTreeNode *n = (BTreeNode *)calloc(1, sizeof(BTreeNode));
    if (!n) return NULL;
    n->is_leaf = is_leaf;
    return n;
}

/* ─────────────────────────── iterative free ─────────────────────── */

static void freeNode(BTreeNode *root) {
    if (!root) return;
    int cap = 4096, top = 0;
    BTreeNode **st = malloc(sizeof(BTreeNode *) * cap);
    st[top++] = root;
    while (top > 0) {
        BTreeNode *n = st[--top];
        if (!n) continue;
        if (!n->is_leaf)
            for (int i = n->n; i >= 0; i--)
                if (n->children[i]) {
                    if (top >= cap) { cap *= 2; st = realloc(st, sizeof(BTreeNode *)*cap); }
                    st[top++] = n->children[i];
                }
        for (int i = 0; i < n->n; i++) { free(n->keys[i]); vectorFree(n->postings[i]); }
        free(n);
    }
    free(st);
}

/* ─────────────────────────── iterative search ───────────────────── */

static Vector *searchNode(const BTreeNode *n, const char *key) {
    while (n) {
        int i = 0;
        while (i < n->n && strcmp(key, n->keys[i]) > 0) i++;
        if (i < n->n && strcmp(key, n->keys[i]) == 0) return n->postings[i];
        if (n->is_leaf) return NULL;
        n = n->children[i];
    }
    return NULL;
}

/* ─────────────────────────── split child ────────────────────────── */

static void splitChild(BTreeNode *x, int i, BTreeNode *y) {
    int t = BTREE_T;
    BTreeNode *z = newNode(y->is_leaf);
    z->n = t - 1;
    for (int j = 0; j < t-1; j++) {
        z->keys[j] = y->keys[j+t]; z->postings[j] = y->postings[j+t];
        y->keys[j+t] = NULL; y->postings[j+t] = NULL;
    }
    if (!y->is_leaf)
        for (int j = 0; j < t; j++) { z->children[j] = y->children[j+t]; y->children[j+t] = NULL; }
    y->n = t - 1;
    for (int j = x->n; j >= i+1; j--) x->children[j+1] = x->children[j];
    x->children[i+1] = z;
    for (int j = x->n-1; j >= i; j--) { x->keys[j+1] = x->keys[j]; x->postings[j+1] = x->postings[j]; }
    x->keys[i] = y->keys[t-1]; x->postings[i] = y->postings[t-1];
    y->keys[t-1] = NULL; y->postings[t-1] = NULL;
    x->n++;
}

/* ─────────────────────────── iterative insert ───────────────────── */

static void insertNonFull(BTreeNode *start, const char *key, int doc_id, const char *title) {
    BTreeNode *n = start;
    while (1) {
        int i = n->n - 1;
        if (n->is_leaf) {
            while (i >= 0 && strcmp(key, n->keys[i]) < 0) {
                n->keys[i+1] = n->keys[i]; n->postings[i+1] = n->postings[i]; i--;
            }
            if (i >= 0 && strcmp(key, n->keys[i]) == 0) { appendPosting(n->postings[i], doc_id, title); return; }
            i++;
            n->keys[i] = strdup(key); n->postings[i] = createPostingList();
            appendPosting(n->postings[i], doc_id, title); n->n++;
            return;
        }
        while (i >= 0 && strcmp(key, n->keys[i]) < 0) i--;
        if (i >= 0 && strcmp(key, n->keys[i]) == 0) { appendPosting(n->postings[i], doc_id, title); return; }
        i++;
        if (n->children[i]->n == BTREE_MAX_KEYS) {
            splitChild(n, i, n->children[i]);
            int cmp = strcmp(key, n->keys[i]);
            if (cmp == 0) { appendPosting(n->postings[i], doc_id, title); return; }
            if (cmp > 0) i++;
        }
        n = n->children[i];
    }
}

/* ─────────────────── recursive traverse (only used for saveIndex) ── */
static void traverseNodeRec(BTreeNode *n,
                            void (*visit)(const char *, Vector *, void *), void *ctx) {
    if (!n) return;
    for (int i = 0; i < n->n; i++) {
        if (!n->is_leaf) traverseNodeRec(n->children[i], visit, ctx);
        visit(n->keys[i], n->postings[i], ctx);
    }
    if (!n->is_leaf) traverseNodeRec(n->children[n->n], visit, ctx);
}

/* ─────────────────────────── public API ────────────────────────── */

BTree *createBTree(void) {
    BTree *t = (BTree *)malloc(sizeof(BTree));
    if (!t) return NULL;
    t->root = newNode(1);
    t->size = 0;
    return t;
}

void freeBTree(BTree *tree) {
    if (!tree) return;
    freeNode(tree->root);
    free(tree);
}

void btreeInsert(BTree *tree, const char *key, int doc_id, const char *title) {
    if (!tree || !key) return;
    BTreeNode *r = tree->root;
    if (r->n == BTREE_MAX_KEYS) {
        BTreeNode *s = newNode(0);
        tree->root     = s;
        s->children[0] = r;
        splitChild(s, 0, r);
        insertNonFull(s, key, doc_id, title);
    } else {
        insertNonFull(r, key, doc_id, title);
    }
    tree->size++;
}

Vector *btreeSearch(const BTree *tree, const char *key) {
    if (!tree || !key || !tree->root) return NULL;
    return searchNode(tree->root, key);
}

void btreeTraverse(const BTree *tree,
                   void (*visit)(const char *, Vector *, void *),
                   void *ctx) {
    if (!tree) return;
    traverseNodeRec(tree->root, visit, ctx);
}