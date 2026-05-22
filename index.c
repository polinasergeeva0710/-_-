#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "index.h"
#include "../avl/avl.h"
#include "../rbtree/rbtree.h"
#include "../btree/btree.h"

TreeType parseType(const char *s) {
    if (!s) return TREE_AVL;
    if (strcmp(s, "rb")    == 0) return TREE_RB;
    if (strcmp(s, "btree") == 0) return TREE_BTREE;
    return TREE_AVL;
}

const char *typeName(TreeType t) {
    switch (t) {
        case TREE_RB:    return "rb";
        case TREE_BTREE: return "btree";
        default:         return "avl";
    }
}

Index *createIndex(TreeType type) {
    Index *idx = (Index *)malloc(sizeof(Index));
    if (!idx) return NULL;
    idx->type = type;
    switch (type) {
        case TREE_RB:    idx->tree = createRBTree();   break;
        case TREE_BTREE: idx->tree = createBTree();    break;
        default:         idx->tree = createAVLTree();  break;
    }
    if (!idx->tree) { free(idx); return NULL; }
    return idx;
}

void freeIndex(Index *idx) {
    if (!idx) return;
    switch (idx->type) {
        case TREE_RB:    freeRBTree((RBTree *)idx->tree);   break;
        case TREE_BTREE: freeBTree((BTree *)idx->tree);     break;
        default:         freeAVLTree((AVLTree *)idx->tree); break;
    }
    free(idx);
}

void insertTerm(Index *idx, const char *term, int doc_id, const char *title) {
    if (!idx || !term) return;
    switch (idx->type) {
        case TREE_RB:    rbInsert((RBTree *)idx->tree,   term, doc_id, title); break;
        case TREE_BTREE: btreeInsert((BTree *)idx->tree, term, doc_id, title); break;
        default:         avlInsert((AVLTree *)idx->tree, term, doc_id, title); break;
    }
}

Vector *lookupTerm(const Index *idx, const char *term) {
    if (!idx || !term) return NULL;
    switch (idx->type) {
        case TREE_RB:    return rbSearch((RBTree *)idx->tree,    term);
        case TREE_BTREE: return btreeSearch((BTree *)idx->tree,  term);
        default:         return avlSearch((AVLTree *)idx->tree,  term);
    }
}

void indexDocument(Index *idx, int doc_id, const char *title,
                   const char **tokens, int n_tokens) {
    for (int i = 0; i < n_tokens; i++)
        insertTerm(idx, tokens[i], doc_id, title);
}

void traverseIndex(const Index *idx,
                   void (*visit)(const char *, Vector *, void *),
                   void *ctx) {
    if (!idx) return;
    switch (idx->type) {
        case TREE_RB:    rbTraverse((RBTree *)idx->tree,    visit, ctx); break;
        case TREE_BTREE: btreeTraverse((BTree *)idx->tree,  visit, ctx); break;
        default:         avlTraverse((AVLTree *)idx->tree,  visit, ctx); break;
    }
}

typedef struct { FILE *f; } SaveCtx;

/*
 * Format: one line per (key, doc_id) pair — avoids huge lines.
 * key \t doc_id \t title
 */
static void visitSave(const char *key, Vector *postings, void *ctx) {
    FILE *f = ((SaveCtx *)ctx)->f;
    size_t n = getVectorSize(postings);
    for (size_t i = 0; i < n; i++) {
        PostingEntry *e = (PostingEntry *)getVectorItem(postings, i);
        char safe_title[MAX_TITLE_LEN];
        strncpy(safe_title, e->title, MAX_TITLE_LEN - 1);
        safe_title[MAX_TITLE_LEN - 1] = '\0';
        for (char *p = safe_title; *p; p++) if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
        fprintf(f, "%s\t%d\t%s\n", key, e->doc_id, safe_title);
    }
}

void saveIndex(const Index *idx, const char *path) {
    if (!idx || !path) return;
    FILE *f = fopen(path, "w");
    if (!f) { perror("saveIndex: fopen"); return; }
    fprintf(f, "# type=%s\n", typeName(idx->type));
    SaveCtx ctx = { f };
    traverseIndex(idx, visitSave, &ctx);
    fclose(f);
}

/*
 * Load: format is now "key \t doc_id \t title" per line.
 * One posting per line — no huge lines, no buffer issues.
 */
Index *loadIndex(const char *path, TreeType type) {
    FILE *f = fopen(path, "r");
    if (!f) { perror("loadIndex: fopen"); return NULL; }

    Index *idx = createIndex(type);
    if (!idx) { fclose(f); return NULL; }

    char *line = (char *)malloc(4096);
    if (!line) { fclose(f); freeIndex(idx); return NULL; }

    while (fgets(line, 4096, f)) {
        if (line[0] == '#') continue;

        /* key \t doc_id \t title */
        char *key  = strtok(line, "\t");
        char *id_s = strtok(NULL, "\t");
        char *titl = strtok(NULL, "\t\n\r");
        if (!key || !id_s || !titl) continue;

        /* trim trailing newline from title */
        int doc_id = atoi(id_s);

        /* check if key already exists — if so append directly */
        Vector *pl = lookupTerm(idx, key);
        if (pl) {
            appendPosting(pl, doc_id, titl);
        } else {
            insertTerm(idx, key, doc_id, titl);
        }
    }
    free(line);
    fclose(f);
    return idx;
}

static char *jsonExtractString(const char *json, const char *field) {
    char needle[128];
    snprintf(needle, sizeof(needle), "\"%s\":", field);
    const char *p = strstr(json, needle);
    if (!p) return NULL;
    p += strlen(needle);
    while (*p == ' ') p++;
    if (*p != '"') return NULL;
    p++;
    const char *end = p;
    while (*end && *end != '"') {
        if (*end == '\\') end++;
        end++;
    }
    size_t len = (size_t)(end - p);
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, p, len);
    out[len] = '\0';
    return out;
}

static int jsonExtractTokens(const char *json, char tokens[][256], int max_tokens) {
    const char *p = strstr(json, "\"tokens\":");
    if (!p) return 0;
    p = strchr(p, '[');
    if (!p) return 0;
    p++;
    int count = 0;
    while (*p && *p != ']' && count < max_tokens) {
        while (*p == ' ' || *p == ',') p++;
        if (*p == '"') {
            p++;
            int j = 0;
            while (*p && *p != '"' && j < 255) tokens[count][j++] = *p++;
            tokens[count][j] = '\0';
            if (*p == '"') p++;
            count++;
        } else if (*p == ']') break;
        else p++;
    }
    return count;
}

void runIndex(TreeType type, const char *data_path, const char *idx_path) {
    FILE *f = fopen(data_path, "r");
    if (!f) { perror("runIndex: fopen"); return; }

    Index *idx = createIndex(type);
    if (!idx) { fclose(f); return; }

    char *line = (char *)malloc(131072);
    if (!line) { fclose(f); freeIndex(idx); return; }
    int doc_count = 0;

    while (fgets(line, 131072, f)) {
        char *doc_id_s = jsonExtractString(line, "doc_id");
        char *title    = jsonExtractString(line, "title");
        if (!doc_id_s || !title) { free(doc_id_s); free(title); continue; }

        int doc_id = atoi(doc_id_s);
        free(doc_id_s);

        char tokens[2048][256];
        int  n_tok = jsonExtractTokens(line, tokens, 2048);

        const char *tok_ptrs[2048];
        for (int i = 0; i < n_tok; i++) tok_ptrs[i] = tokens[i];

        indexDocument(idx, doc_id, title, tok_ptrs, n_tok);
        free(title);
        doc_count++;
        if (doc_count % 10000 == 0)
            fprintf(stderr, "Indexed %d documents\n", doc_count);
    }
    free(line);
    fclose(f);

    fprintf(stderr, "Total indexed: %d documents\n", doc_count);
    saveIndex(idx, idx_path);
    fprintf(stderr, "Index saved to %s\n", idx_path);
    freeIndex(idx);
}