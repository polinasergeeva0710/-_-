#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include "search.h"



static int tokenizeQuery(const char *query, char tokens[][256], int max) {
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
    int count;
    char title[MAX_TITLE_LEN];
} DocScore;

static int cmpDocScore(const void *a, const void *b) {
    return ((DocScore *)b)->count - ((DocScore *)a)->count;
}

Vector *intersectPostings(Vector **lists, int n) {
    if (!lists || n == 0) return NULL;

    int shortest = 0;
    for (int i = 1; i < n; i++)
        if (getVectorSize(lists[i]) < getVectorSize(lists[shortest]))
            shortest = i;

    Vector *result = createVector(sizeof(DocScore));
    size_t  sz0    = getVectorSize(lists[shortest]);

    for (size_t i = 0; i < sz0; i++) {
        PostingEntry *e0 = (PostingEntry *)getVectorItem(lists[shortest], i);
        int  doc_id = e0->doc_id;
        int  score  = 1;
        int  found  = 1;

        for (int li = 0; li < n && found; li++) {
            if (li == shortest) continue;
            int in_list = 0;
            size_t sz = getVectorSize(lists[li]);
            for (size_t j = 0; j < sz; j++) {
                PostingEntry *e = (PostingEntry *)getVectorItem(lists[li], j);
                if (e->doc_id == doc_id) { score++; in_list = 1; }
            }
            if (!in_list) found = 0;
        }

        if (found) {
            int already = 0;
            for (size_t k = 0; k < result->size; k++) {
                if (((DocScore *)getVectorItem(result, k))->doc_id == doc_id) {
                    already = 1; break;
                }
            }
            if (!already) {
                DocScore ds;
                ds.doc_id = doc_id;
                ds.count  = score;
                strncpy(ds.title, e0->title, MAX_TITLE_LEN - 1);
                ds.title[MAX_TITLE_LEN - 1] = '\0';
                appendVectorItem(result, &ds);
            }
        }
    }

    if (result->size > 1)
        qsort(result->data, result->size, result->elem_size, cmpDocScore);

    return result;
}

SearchResults *search(Index *idx, const char *query) {
    clock_t t0 = clock();

    SearchResults *sr = (SearchResults *)malloc(sizeof(SearchResults));
    if (!sr) return NULL;
    sr->results = NULL;
    sr->total   = 0;
    sr->time_ms = 0.0;

    char tokens[64][256];
    int  n = tokenizeQuery(query, tokens, 64);

    if (n == 0) {
        sr->results = createVector(sizeof(SearchResult));
        return sr;
    }

    Vector **lists = (Vector **)malloc(n * sizeof(Vector *));
    if (!lists) { free(sr); return NULL; }
    int valid = 0;
    for (int i = 0; i < n; i++) {
        Vector *pl = lookupTerm(idx, tokens[i]);
        if (pl) lists[valid++] = pl;
    }

    Vector *matched = NULL;
    if (valid == 0) {
        matched = createVector(sizeof(DocScore));
    } else if (valid == 1) {
        matched = createVector(sizeof(DocScore));
        size_t sz = getVectorSize(lists[0]);
        for (size_t i = 0; i < sz; i++) {
            PostingEntry *e = (PostingEntry *)getVectorItem(lists[0], i);
            DocScore ds;
            ds.doc_id = e->doc_id;
            ds.count  = 1;
            strncpy(ds.title, e->title, MAX_TITLE_LEN - 1);
            ds.title[MAX_TITLE_LEN - 1] = '\0';
            appendVectorItem(matched, &ds);
        }
    } else {
        matched = intersectPostings(lists, valid);
    }
    free(lists);

    sr->total   = (int)getVectorSize(matched);
    sr->results = createVector(sizeof(SearchResult));

    int top = sr->total < 10 ? sr->total : 10;
    for (int i = 0; i < top; i++) {
        DocScore   *ds = (DocScore *)getVectorItem(matched, i);
        SearchResult r;
        r.doc_id = ds->doc_id;
        r.score  = ds->count;
        strncpy(r.title, ds->title, MAX_TITLE_LEN - 1);
        r.title[MAX_TITLE_LEN - 1] = '\0';
        appendVectorItem(sr->results, &r);
    }
    vectorFree(matched);

    sr->time_ms = (double)(clock() - t0) / CLOCKS_PER_SEC * 1000.0;

    return sr;
}

void printResultsText(const SearchResults *sr) {
    if (!sr) return;
    printf("Found: %d  (%.1f ms)\n", sr->total, sr->time_ms);
    size_t n = getVectorSize(sr->results);
    for (size_t i = 0; i < n; i++) {
        SearchResult *r = (SearchResult *)getVectorItem(sr->results, i);
        printf("%zu. [%d] %s  (score=%d)\n", i + 1, r->doc_id, r->title, r->score);
    }
}

static void printJsonString(const char *s) {
    putchar('"');
    for (; *s; s++) {
        if      (*s == '"')  printf("\\\"");
        else if (*s == '\\') printf("\\\\");
        else if (*s == '\n') printf("\\n");
        else if (*s == '\r') printf("\\r");
        else if (*s == '\t') printf("\\t");
        else                 putchar(*s);
    }
    putchar('"');
}

void printResultsJSON(const SearchResults *sr) {
    if (!sr) { printf("{\"total\":0,\"time_ms\":0,\"results\":[]}\n"); return; }
    size_t n = getVectorSize(sr->results);
    printf("{\n  \"total\": %d,\n  \"time_ms\": %.2f,\n  \"results\": [\n",
           sr->total, sr->time_ms);
    for (size_t i = 0; i < n; i++) {
        SearchResult *r = (SearchResult *)getVectorItem(sr->results, i);
        printf("    {\"doc_id\": %d, \"title\": ", r->doc_id);
        printJsonString(r->title);
        printf(", \"score\": %d}", r->score);
        if (i + 1 < n) putchar(',');
        putchar('\n');
    }
    printf("  ]\n}\n");
}

void freeSearchResults(SearchResults *sr) {
    if (!sr) return;
    vectorFree(sr->results);
    free(sr);
}