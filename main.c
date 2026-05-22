#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "index/index.h"
#include "index/search.h"

#ifdef _WIN32
#include <windows.h>

/* Run the real work on a thread with a larger stack (64 MB) */
typedef struct {
    int    argc;
    char **argv;
    int    result;
} ThreadArgs;

static void runSearch(TreeType type, const char *idx_path,
                      const char *query, int json_out) {
    Index *idx = loadIndex(idx_path, type);
    if (!idx) { fprintf(stderr, "Failed to load index: %s\n", idx_path); exit(1); }
    SearchResults *sr = search(idx, query);
    if (json_out) printResultsJSON(sr);
    else          printResultsText(sr);
    freeSearchResults(sr);
    freeIndex(idx);
}

static int realMain(int argc, char *argv[]);

static DWORD WINAPI threadMain(LPVOID param) {
    ThreadArgs *a = (ThreadArgs *)param;
    a->result = realMain(a->argc, a->argv);
    return 0;
}

int main(int argc, char *argv[]) {
    ThreadArgs args = { argc, argv, 0 };
    HANDLE h = CreateThread(NULL, 64 * 1024 * 1024, threadMain, &args, 0, NULL);
    if (!h) return realMain(argc, argv);
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
    return args.result;
}

static int realMain(int argc, char *argv[])
#else

static void runSearch(TreeType type, const char *idx_path,
                      const char *query, int json_out) {
    Index *idx = loadIndex(idx_path, type);
    if (!idx) { fprintf(stderr, "Failed to load index: %s\n", idx_path); exit(1); }
    SearchResults *sr = search(idx, query);
    if (json_out) printResultsJSON(sr);
    else          printResultsText(sr);
    freeSearchResults(sr);
    freeIndex(idx);
}

int main(int argc, char *argv[])
#endif
{
    if (argc < 3) {
        fprintf(stderr,
            "Usage:\n"
            "  %s index  --type=<avl|rb|btree> [--data=PATH] [--index=PATH]\n"
            "  %s search --type=<avl|rb|btree> [--index=PATH] [--json] \"query\"\n",
            argv[0], argv[0]);
        return 1;
    }

    const char *mode      = argv[1];
    TreeType    type      = TREE_AVL;
    const char *data_path = "data/processed/docs.jsonl";
    char        idx_path[512] = {0};
    int         json_out  = 0;
    const char *query     = NULL;

    for (int i = 2; i < argc; i++) {
        if      (strncmp(argv[i], "--type=",  7) == 0) type = parseType(argv[i] + 7);
        else if (strncmp(argv[i], "--data=",  7) == 0) data_path = argv[i] + 7;
        else if (strncmp(argv[i], "--index=", 8) == 0)
            strncpy(idx_path, argv[i] + 8, sizeof(idx_path) - 1);
        else if (strcmp(argv[i], "--json")    == 0)    json_out = 1;
        else if (argv[i][0] != '-')                    query = argv[i];
    }

    if (idx_path[0] == '\0')
        snprintf(idx_path, sizeof(idx_path), "data/index_%s.txt", typeName(type));

    if (strcmp(mode, "index") == 0) {
        runIndex(type, data_path, idx_path);
    } else if (strcmp(mode, "search") == 0) {
        if (!query) { fprintf(stderr, "No query provided\n"); return 1; }
        runSearch(type, idx_path, query, json_out);
    } else {
        fprintf(stderr, "Unknown mode: %s\n", mode);
        return 1;
    }
    return 0;
}