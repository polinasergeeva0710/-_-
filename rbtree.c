#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rbtree.h"



static RBNode *newNode(RBTree *t, const char *key) {
    RBNode *n   = (RBNode *)malloc(sizeof(RBNode));
    if (!n) return NULL;
    n->key      = strdup(key);
    n->color    = RB_RED;
    n->postings = createPostingList();
    n->left     = t->nil;
    n->right    = t->nil;
    n->parent   = t->nil;
    return n;
}

static void rotateLeft(RBTree *t, RBNode *x) {
    RBNode *y   = x->right;
    x->right    = y->left;
    if (y->left != t->nil) y->left->parent = x;
    y->parent   = x->parent;
    if (x->parent == t->nil)      t->root    = y;
    else if (x == x->parent->left) x->parent->left  = y;
    else                           x->parent->right = y;
    y->left   = x;
    x->parent = y;
}

static void rotateRight(RBTree *t, RBNode *y) {
    RBNode *x   = y->left;
    y->left     = x->right;
    if (x->right != t->nil) x->right->parent = y;
    x->parent   = y->parent;
    if (y->parent == t->nil)      t->root    = x;
    else if (y == y->parent->right) y->parent->right = x;
    else                            y->parent->left  = x;
    x->right  = y;
    y->parent = x;
}

static void insertFixup(RBTree *t, RBNode *z) {
    while (z->parent->color == RB_RED) {
        if (z->parent == z->parent->parent->left) {
            RBNode *y = z->parent->parent->right;
            if (y->color == RB_RED) {                 
                z->parent->color         = RB_BLACK;
                y->color                 = RB_BLACK;
                z->parent->parent->color = RB_RED;
                z = z->parent->parent;
            } else {
                if (z == z->parent->right) {          
                    z = z->parent;
                    rotateLeft(t, z);
                }
                z->parent->color         = RB_BLACK;   
                z->parent->parent->color = RB_RED;
                rotateRight(t, z->parent->parent);
            }
        } else {
            RBNode *y = z->parent->parent->left;
            if (y->color == RB_RED) {
                z->parent->color         = RB_BLACK;
                y->color                 = RB_BLACK;
                z->parent->parent->color = RB_RED;
                z = z->parent->parent;
            } else {
                if (z == z->parent->left) {
                    z = z->parent;
                    rotateRight(t, z);
                }
                z->parent->color         = RB_BLACK;
                z->parent->parent->color = RB_RED;
                rotateLeft(t, z->parent->parent);
            }
        }
    }
    t->root->color = RB_BLACK;
}



static void freeNodes(RBTree *t, RBNode *n) {
    if (!n || n == t->nil) return;
    freeNodes(t, n->left);
    freeNodes(t, n->right);
    free(n->key);
    vectorFree(n->postings);
    free(n);
}

static void traverseNode(RBTree *t, RBNode *n,
                         void (*visit)(const char *, Vector *, void *),
                         void *ctx) {
    if (!n || n == t->nil) return;
    traverseNode(t, n->left,  visit, ctx);
    visit(n->key, n->postings, ctx);
    traverseNode(t, n->right, visit, ctx);
}

RBTree *createRBTree(void) {
    RBTree *t = (RBTree *)malloc(sizeof(RBTree));
    if (!t) return NULL;
    t->nil = (RBNode *)calloc(1, sizeof(RBNode));
    if (!t->nil) { free(t); return NULL; }
    t->nil->color    = RB_BLACK;
    t->nil->key      = NULL;
    t->nil->postings = NULL;
    t->nil->left     = t->nil->right = t->nil->parent = t->nil;

    t->root = t->nil;
    t->size = 0;
    return t;
}

void freeRBTree(RBTree *tree) {
    if (!tree) return;
    freeNodes(tree, tree->root);
    free(tree->nil);
    free(tree);
}

void rbInsert(RBTree *tree, const char *key, int doc_id, const char *title) {
    if (!tree || !key) return;
    RBNode *cur = tree->root;
    while (cur != tree->nil) {
        int cmp = strcmp(key, cur->key);
        if      (cmp < 0) cur = cur->left;
        else if (cmp > 0) cur = cur->right;
        else {
            appendPosting(cur->postings, doc_id, title);
            return;
        }
    }

    RBNode *z = newNode(tree, key);
    appendPosting(z->postings, doc_id, title);

    RBNode *y = tree->nil;
    cur       = tree->root;
    while (cur != tree->nil) {
        y   = cur;
        cur = strcmp(key, cur->key) < 0 ? cur->left : cur->right;
    }
    z->parent = y;
    if (y == tree->nil)           tree->root = z;
    else if (strcmp(key, y->key) < 0) y->left = z;
    else                              y->right = z;

    insertFixup(tree, z);
    tree->size++;
}

Vector *rbSearch(const RBTree *tree, const char *key) {
    if (!tree || !key) return NULL;
    RBNode *cur = tree->root;
    while (cur != tree->nil) {
        int cmp = strcmp(key, cur->key);
        if      (cmp < 0) cur = cur->left;
        else if (cmp > 0) cur = cur->right;
        else              return cur->postings;
    }
    return NULL;
}

void rbTraverse(const RBTree *tree,
                void (*visit)(const char *, Vector *, void *),
                void *ctx) {
    if (!tree) return;
    traverseNode((RBTree *)tree, tree->root, visit, ctx);
}