#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "avl.h"

static int height(AVLNode *n) {
    return n ? n->height : 0;
}

static int bfactor(AVLNode *n) {
    return n ? height(n->left) - height(n->right) : 0;
}

static void updateHeight(AVLNode *n) {
    if (!n) return;
    int lh = height(n->left);
    int rh = height(n->right);
    n->height = 1 + (lh > rh ? lh : rh);
}

static AVLNode *newNode(const char *key) {
    AVLNode *n = (AVLNode *)malloc(sizeof(AVLNode));
    if (!n) return NULL;
    n->key      = strdup(key);
    n->height   = 1;
    n->postings = createPostingList();
    n->left     = n->right = NULL;
    return n;
}
static AVLNode *rotateRight(AVLNode *y) {
    AVLNode *x  = y->left;
    AVLNode *T2 = x->right;
    x->right = y;
    y->left  = T2;
    updateHeight(y);
    updateHeight(x);
    return x;
}

static AVLNode *rotateLeft(AVLNode *x) {
    AVLNode *y  = x->right;
    AVLNode *T2 = y->left;
    y->left  = x;
    x->right = T2;
    updateHeight(x);
    updateHeight(y);
    return y;
}

static AVLNode *balance(AVLNode *n) {
    updateHeight(n);
    int bf = bfactor(n);

    if (bf > 1) {
        if (bfactor(n->left) < 0)
            n->left = rotateLeft(n->left);
        return rotateRight(n);
    }
    if (bf < -1) {
        if (bfactor(n->right) > 0)
            n->right = rotateRight(n->right);
        return rotateLeft(n);
    }
    return n;
}



static AVLNode *insertNode(AVLNode *node, const char *key,
                           int doc_id, const char *title) {
    if (!node) {
        AVLNode *n = newNode(key);
        appendPosting(n->postings, doc_id, title);
        return n;
    }

    int cmp = strcmp(key, node->key);
    if (cmp < 0)
        node->left  = insertNode(node->left,  key, doc_id, title);
    else if (cmp > 0)
        node->right = insertNode(node->right, key, doc_id, title);
    else
        appendPosting(node->postings, doc_id, title);

    return balance(node);
}



static void freeNode(AVLNode *n) {
    if (!n) return;
    freeNode(n->left);
    freeNode(n->right);
    free(n->key);
    vectorFree(n->postings);
    free(n);
}

static void traverseNode(AVLNode *n,
                         void (*visit)(const char *, Vector *, void *),
                         void *ctx) {
    if (!n) return;
    traverseNode(n->left,  visit, ctx);
    visit(n->key, n->postings, ctx);
    traverseNode(n->right, visit, ctx);
}



AVLTree *createAVLTree(void) {
    AVLTree *t = (AVLTree *)malloc(sizeof(AVLTree));
    if (!t) return NULL;
    t->root = NULL;
    t->size = 0;
    return t;
}

void freeAVLTree(AVLTree *tree) {
    if (!tree) return;
    freeNode(tree->root);
    free(tree);
}

void avlInsert(AVLTree *tree, const char *key, int doc_id, const char *title) {
    if (!tree || !key) return;
    Vector *existing = avlSearch(tree, key);
    tree->root = insertNode(tree->root, key, doc_id, title);
    if (!existing) tree->size++;
}

Vector *avlSearch(const AVLTree *tree, const char *key) {
    if (!tree || !key) return NULL;
    AVLNode *cur = tree->root;
    while (cur) {
        int cmp = strcmp(key, cur->key);
        if      (cmp < 0) cur = cur->left;
        else if (cmp > 0) cur = cur->right;
        else              return cur->postings;
    }
    return NULL;
}

void avlTraverse(const AVLTree *tree,
                 void (*visit)(const char *, Vector *, void *),
                 void *ctx) {
    if (!tree) return;
    traverseNode(tree->root, visit, ctx);
}