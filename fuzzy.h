#pragma once

#include "index.h"

typedef struct {
    char     term[256];
    int      distance;
    Vector  *postings;
} FuzzyCandidate;

typedef struct {
    Vector  *results;
    int      total;
    double   time_ms;
    Vector  *candidates;
} FuzzyResults;

int levenshteinDistance(const char *a, const char *b);
Vector *fuzzyFindCandidates(const Index *idx, const char *term, int max_dist);
FuzzyResults *fuzzySearch(Index *idx, const char *query, int max_dist);
void printFuzzyResultsJSON(const FuzzyResults *fr);
void freeFuzzyResults(FuzzyResults *fr);