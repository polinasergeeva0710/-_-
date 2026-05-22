#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "fuzzy.h"
#include "search.h"
#include "../avl/avl.h"
#include "../rbtree/rbtree.h"
#include "../btree/btree.h"

static int min3(int a, int b, int c) {
    int m = a < b ? a : b;
    return m < c ? m : c;
}

int levenshteinDistance(const char *a, const char *b) {
    int la = (int)strlen(a);
    int lb = (int)strlen(b);
    int d[la + 1][lb + 1];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++)
        for (int j = 1; j <= lb; j++)
            d[i][j] = min3(d[i - 1][j] + 1,
                           d[i][j - 1] + 1,
                           d[i - 1][j - 1] + (a[i - 1] != b[j - 1] ? 1 : 0));
    return d[la][lb];
}

typedef struct {
    const char *query_term;
    int         max_dist;
    Vector     *candidates;
} FuzzyCtx;

static void fuzzyVisit(const char *key, Vector *postings, void *ctx) {
    FuzzyCtx *fc = (FuzzyCtx *)ctx;
    int dist = levenshteinDistance(fc->query_term, key);
    if (dist <= fc->max_dist) {
        FuzzyCandidate cand;
        strncpy(cand.term, key, 255);
        cand.term[255] = '\0';
        cand.distance  = dist;
        cand.postings  = postings;
        appendVectorItem(fc->candidates, &cand);
    }
}

Vector *fuzzyFindCandidates(const Index *idx, const char *term, int max_dist) {
    if (!idx || !term) return NULL;
    Vector *candidates = createVector(sizeof(FuzzyCandidate));
    if (!candidates) return NULL;
    FuzzyCtx ctx = { term, max_dist, candidates };
    traverseIndex(idx, fuzzyVisit, &ctx);
    return candidates;
}

static int tokenizeQueryFuzzy(const char *query, char tokens[][256], int max) {
    int count = 0;
    const char *p = query;
    while (*p && count < max) {
        while (*p && !isalnum((unsigned char)*p)) p++;
        if (!*p) break;
        int j = 0;
        while (*p && (isalnum((unsigned char)*p) || *p == '_') && j < 255)
            tokens[count][j++] = tolower((unsigned char)*p++);
        tokens[count][j] = '\0';
        if (j > 2) count++;
    }
    return count;
}

typedef struct {
    int doc_id;
    int score;
    int total_dist;
    int term_count;
    char title[MAX_TITLE_LEN];
} FuzzyDocScore;

static int cmpFuzzyDocScore(const void *a, const void *b) {
    const FuzzyDocScore *fa = (const FuzzyDocScore *)a;
    const FuzzyDocScore *fb = (const FuzzyDocScore *)b;
    int sa = fa->score * 10 - fa->total_dist;
    int sb = fb->score * 10 - fb->total_dist;
    if (sb != sa) return sb - sa;
    return fb->score - fa->score;
}

FuzzyResults *fuzzySearch(Index *idx, const char *query, int max_dist) {
    clock_t t0 = clock();
    FuzzyResults *fr = (FuzzyResults *)malloc(sizeof(FuzzyResults));
    if (!fr) return NULL;
    fr->results    = NULL;
    fr->candidates = NULL;
    fr->total      = 0;
    fr->time_ms    = 0.0;

    char tokens[64][256];
    int  n = tokenizeQueryFuzzy(query, tokens, 64);

    if (n == 0) {
        fr->results    = createVector(sizeof(SearchResult));
        fr->candidates = createVector(sizeof(FuzzyCandidate));
        fr->time_ms = (double)(clock() - t0) / CLOCKS_PER_SEC * 1000.0;
        return fr;
    }

    fr->candidates = createVector(sizeof(FuzzyCandidate));
    Vector *all_lists[1024];
    int     list_count = 0;

    for (int ti = 0; ti < n; ti++) {
        Vector *cands = fuzzyFindCandidates(idx, tokens[ti], max_dist);
        if (!cands) continue;
        for (size_t ci = 0; ci < getVectorSize(cands); ci++) {
            FuzzyCandidate *cand = (FuzzyCandidate *)getVectorItem(cands, ci);
            appendVectorItem(fr->candidates, cand);
            if (cand->postings && list_count < 1024)
                all_lists[list_count++] = cand->postings;
        }
        vectorFree(cands);
    }

    Vector *doc_scores = createVector(sizeof(FuzzyDocScore));
    for (int li = 0; li < list_count; li++) {
        size_t sz = getVectorSize(all_lists[li]);
        for (size_t pi = 0; pi < sz; pi++) {
            PostingEntry *e = (PostingEntry *)getVectorItem(all_lists[li], pi);
            int found = 0;
            for (size_t di = 0; di < getVectorSize(doc_scores); di++) {
                FuzzyDocScore *ds = (FuzzyDocScore *)getVectorItem(doc_scores, di);
                if (ds->doc_id == e->doc_id) { ds->score++; ds->term_count++; found = 1; break; }
            }
            if (!found) {
                FuzzyDocScore ds;
                ds.doc_id = e->doc_id; ds.score = 1; ds.total_dist = 0; ds.term_count = 1;
                strncpy(ds.title, e->title, MAX_TITLE_LEN - 1);
                ds.title[MAX_TITLE_LEN - 1] = '\0';
                appendVectorItem(doc_scores, &ds);
            }
        }
    }

    for (size_t i = 0; i < getVectorSize(fr->candidates); i++) {
        FuzzyCandidate *cand = (FuzzyCandidate *)getVectorItem(fr->candidates, i);
        if (!cand->postings) continue;
        size_t sz = getVectorSize(cand->postings);
        for (size_t pi = 0; pi < sz; pi++) {
            PostingEntry *e = (PostingEntry *)getVectorItem(cand->postings, pi);
            for (size_t di = 0; di < getVectorSize(doc_scores); di++) {
                FuzzyDocScore *ds = (FuzzyDocScore *)getVectorItem(doc_scores, di);
                if (ds->doc_id == e->doc_id) { ds->total_dist += cand->distance; break; }
            }
        }
    }

    if (getVectorSize(doc_scores) > 1)
        qsort(doc_scores->data, doc_scores->size, doc_scores->elem_size, cmpFuzzyDocScore);

    fr->total   = (int)getVectorSize(doc_scores);
    fr->results = createVector(sizeof(SearchResult));
    int top = fr->total < 10 ? fr->total : 10;
    for (int i = 0; i < top; i++) {
        FuzzyDocScore *ds = (FuzzyDocScore *)getVectorItem(doc_scores, i);
        SearchResult r;
        r.doc_id = ds->doc_id;
        r.score  = ds->score * 10 - ds->total_dist;
        strncpy(r.title, ds->title, MAX_TITLE_LEN - 1);
        r.title[MAX_TITLE_LEN - 1] = '\0';
        appendVectorItem(fr->results, &r);
    }
    vectorFree(doc_scores);
    fr->time_ms = (double)(clock() - t0) / CLOCKS_PER_SEC * 1000.0;
    return fr;
}

void printFuzzyResultsJSON(const FuzzyResults *fr) {
    if (!fr) { printf("{\"total\":0,\"time_ms\":0,\"results\":[]}\n"); return; }
    size_t n = getVectorSize(fr->results);
    printf("{\n  \"total\": %d,\n  \"time_ms\": %.2f,\n  \"results\": [\n", fr->total, fr->time_ms);
    for (size_t i = 0; i < n; i++) {
        SearchResult *r = (SearchResult *)getVectorItem(fr->results, i);
        printf("    {\"doc_id\": %d, \"title\": \"%s\", \"score\": %d}", r->doc_id, r->title, r->score);
        if (i + 1 < n) putchar(',');
        putchar('\n');
    }
    printf("  ]\n}\n");
}

void freeFuzzyResults(FuzzyResults *fr) {
    if (!fr) return;
    vectorFree(fr->results);
    vectorFree(fr->candidates);
    free(fr);
}