#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include "avl.h"

#define PASS(name) printf("  [PASS] %s\n", name)

static int treeHeight(AVLNode *n) {
    return n ? n->height : 0;
}
static int isBalanced(AVLNode *n) {
    if (!n) return 1;
    int diff = treeHeight(n->left) - treeHeight(n->right);
    if (diff < -1 || diff > 1) return 0;
    return isBalanced(n->left) && isBalanced(n->right);
}


static void test_insert_search_basic(void) {
    AVLTree *t = createAVLTree();
    avlInsert(t, "python", 1, "Python Tips");
    avlInsert(t, "list",   2, "List Tutorial");
    avlInsert(t, "sort",   3, "Sorting Guide");

    Vector *r = avlSearch(t, "python");
    assert(r != NULL);
    assert(getVectorSize(r) == 1);
    PostingEntry *e = (PostingEntry *)getVectorItem(r, 0);
    assert(e->doc_id == 1);
    assert(strcmp(e->title, "Python Tips") == 0);

    assert(avlSearch(t, "nonexistent") == NULL);
    freeAVLTree(t);
    PASS("insert_search_basic");
}

static void test_duplicate_key(void) {
    AVLTree *t = createAVLTree();
    avlInsert(t, "python", 1, "Doc 1");
    avlInsert(t, "python", 2, "Doc 2");
    avlInsert(t, "python", 3, "Doc 3");

    Vector *r = avlSearch(t, "python");
    assert(r != NULL);
    assert(getVectorSize(r) == 3);
    assert(t->size == 1);  
    freeAVLTree(t);
    PASS("duplicate_key");
}

static void test_balance_maintained(void) {
    AVLTree *t = createAVLTree();
    const char *keys[] = {"a","b","c","d","e","f","g","h","i","j"};
    for (int i = 0; i < 10; i++)
        avlInsert(t, keys[i], i, "title");

    assert(isBalanced(t->root));
    assert(t->size == 10);
    freeAVLTree(t);
    PASS("balance_maintained");
}

static void test_large_insert(void) {
    AVLTree *t = createAVLTree();
    char key[32];
    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof(key), "word%04d", i);
        avlInsert(t, key, i, "title");
    }
    assert(t->size == 1000);
    assert(isBalanced(t->root));

    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof(key), "word%04d", i);
        assert(avlSearch(t, key) != NULL);
    }
    freeAVLTree(t);
    PASS("large_insert");
}

static int traverseCount;
static void countVisit(const char *key, Vector *p, void *ctx) {
    (void)key; (void)p; (void)ctx;
    traverseCount++;
}

static void test_traverse(void) {
    AVLTree *t = createAVLTree();
    avlInsert(t, "c", 1, "C");
    avlInsert(t, "a", 2, "A");
    avlInsert(t, "b", 3, "B");

    traverseCount = 0;
    avlTraverse(t, countVisit, NULL);
    assert(traverseCount == 3);
    freeAVLTree(t);
    PASS("traverse");
}

int main(void) {
    printf(" AVL Tree Tests\n");
    test_insert_search_basic();
    test_duplicate_key();
    test_balance_maintained();
    test_large_insert();
    test_traverse();
    printf("All AVL tests passed!\n\n");
    return 0;
}