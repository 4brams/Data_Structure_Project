#include "adapters/ext_benchmark.h"
#include "adapters/importer.h"
#include "ds/queue.h"
#include "engine/db_engine.h"
#include "engine/query_engine.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_help(void) {
    printf("\n=== SatNOGS Multi-Index Query Engine Commands ===\n");
    printf("  import <path>            Import .tsv, .h5 file, or directory into Hash/AVL indexes\n");
    printf("  batch <p1> <p2> ...      Enqueue multiple files into FIFO Queue & batch import\n");
    printf("  sat <name>               Fast Hash Table lookup by satellite name\n");
    printf("  id <obs_id>              Fast Hash Table lookup by observation ID\n");
    printf("  query <expr>             Composite query via Stack Infix->Postfix & Indexes\n");
    printf("                           e.g. sat=PEARL-1B AND (time>=2026-11-01 OR freq>=400M)\n");
    printf("  postfix <expr>           Show Stack-converted postfix expression without executing\n");
    printf("  topk <K> [expr]          Find Top-K strongest signals (Size-K Min Heap)\n");
    printf("  list [limit]             List loaded observations (default limit: 20)\n");
    printf("  stats                    Show Hash Table & AVL Tree structural statistics\n");
    printf("  bench [N]                Benchmark custom indexes vs Linear Scan (optional synthetic N)\n");
    printf("  help                     Show this command list\n");
    printf("  exit | quit              Free all indexes and exit\n\n");
}

static void trim_newline(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || isspace((unsigned char)s[n - 1]))) {
        s[--n] = '\0';
    }
}

static const char *skip_ws(const char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    return s;
}

static void run_query_and_print(const SatnogsDB *db, const char *expr, int top_k) {
    QueryPlanInfo info;
    double t0 = bench_now_us();
    ObsResultSet *res = query_execute(db, expr, &info);
    double t1 = bench_now_us();

    if (!res) {
        printf("[Query Error] %s\n", info.error_msg);
        return;
    }

    printf("[Query] Postfix : %s\n", info.postfix_expr);
    printf("[Query] Indexes : %s%s%s | Time: %.2f us | Matches: %d\n",
           info.used_hash_index ? "[HashTable] " : "",
           info.used_avl_index ? "[AVLTree] " : "",
           info.used_scan_filter ? "[SignalFilter] " : "",
           t1 - t0,
           res->count);

    if (top_k > 0) {
        ObsResultSet *top = db_top_k_signal(res, top_k);
        printf("[Top-%d Strongest Signals]\n", top_k);
        obs_set_print(top, top_k);
        obs_set_free(top);
    } else {
        obs_set_print(res, 20);
    }
    obs_set_free(res);
}

static void print_usage(const char *prog) {
    printf("Usage: %s [options]\n", prog);
    printf("  --import <path>   Import .tsv, .h5 file, or directory (repeatable)\n");
    printf("  --query <expr>    Execute query expression\n");
    printf("  --topk <K>        Return Top-K strongest observations (all or matching --query)\n");
    printf("  --bench [N]       Run performance benchmark (optional synthetic N)\n");
    printf("  --no-repl         Exit after executing command-line options\n");
    printf("  --help            Show this help\n");
}

int main(int argc, char **argv) {
    SatnogsDB *db = db_create(1021);
    if (!db) {
        fprintf(stderr, "Failed to initialize SatnogsDB.\n");
        return 1;
    }

    Queue *cli_imports = queue_create();
    const char *cli_query = NULL;
    int cli_topk = 0;
    int cli_bench = -1;
    int no_repl = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            queue_free(cli_imports);
            db_destroy(db);
            return 0;
        } else if (strcmp(argv[i], "--import") == 0 && i + 1 < argc) {
            queue_enqueue(cli_imports, argv[++i]);
        } else if (strcmp(argv[i], "--query") == 0 && i + 1 < argc) {
            cli_query = argv[++i];
        } else if (strcmp(argv[i], "--topk") == 0 && i + 1 < argc) {
            cli_topk = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--bench") == 0) {
            cli_bench = 0;
            if (i + 1 < argc && isdigit((unsigned char)argv[i + 1][0])) {
                cli_bench = atoi(argv[++i]);
            }
        } else if (strcmp(argv[i], "--no-repl") == 0) {
            no_repl = 1;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            queue_free(cli_imports);
            db_destroy(db);
            return 1;
        }
    }

    if (!queue_is_empty(cli_imports)) {
        int added = import_batch_queue(db, cli_imports);
        printf("[Init] Total imported records: %d (DB total: %d)\n", added, db->count);
    }
    queue_free(cli_imports);

    if (cli_query) {
        run_query_and_print(db, cli_query, cli_topk);
    } else if (cli_topk > 0) {
        ObsResultSet *all = db_all_records(db);
        ObsResultSet *top = db_top_k_signal(all, cli_topk);
        printf("[Top-%d Strongest Signals]\n", cli_topk);
        obs_set_print(top, cli_topk);
        obs_set_free(top);
        obs_set_free(all);
    }

    if (cli_bench >= 0) {
        benchmark_run(db, cli_bench);
    }

    if (no_repl) {
        db_destroy(db);
        return 0;
    }

    printf("==========================================================\n");
    printf(" SatNOGS Multi-Index Satellite Observation Database\n");
    printf(" Indexes: NameHash | IdHash | TimeAVL | FreqAVL | MinHeap\n");
    printf(" Loaded : %d observation(s). Type 'help' for commands.\n", db->count);
    printf("==========================================================\n");

    char line[1024];
    while (1) {
        printf("satnogs> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        trim_newline(line);
        const char *cmd = skip_ws(line);
        if (*cmd == '\0') continue;

        if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "quit") == 0) {
            break;
        } else if (strcmp(cmd, "help") == 0) {
            print_help();
        } else if (strcmp(cmd, "stats") == 0) {
            db_print_stats(db);
        } else if (strncmp(cmd, "list", 4) == 0 && (cmd[4] == '\0' || isspace((unsigned char)cmd[4]))) {
            int limit = 20;
            const char *arg = skip_ws(cmd + 4);
            if (*arg) limit = atoi(arg);
            ObsResultSet *all = db_all_records(db);
            obs_set_print(all, limit);
            obs_set_free(all);
        } else if (strncmp(cmd, "import ", 7) == 0) {
            const char *path = skip_ws(cmd + 7);
            Queue *q = queue_create();
            queue_enqueue(q, path);
            int added = import_batch_queue(db, q);
            queue_free(q);
            printf("[Import] Added %d record(s). DB total: %d\n", added, db->count);
        } else if (strncmp(cmd, "batch ", 6) == 0) {
            char buf[1024];
            snprintf(buf, sizeof(buf), "%s", skip_ws(cmd + 6));
            Queue *q = queue_create();
            char *tok = strtok(buf, " \t");
            while (tok) {
                queue_enqueue(q, tok);
                tok = strtok(NULL, " \t");
            }
            int added = import_batch_queue(db, q);
            queue_free(q);
            printf("[Batch] Added %d record(s). DB total: %d\n", added, db->count);
        } else if (strncmp(cmd, "sat ", 4) == 0) {
            const char *sat = skip_ws(cmd + 4);
            double t0 = bench_now_us();
            ObsResultSet *res = db_find_by_sat(db, sat);
            double t1 = bench_now_us();
            printf("[NameHash] '%s' -> %d match(es) in %.2f us\n", sat, res->count, t1 - t0);
            obs_set_print(res, 20);
            obs_set_free(res);
        } else if (strncmp(cmd, "id ", 3) == 0) {
            long oid = strtol(skip_ws(cmd + 3), NULL, 10);
            double t0 = bench_now_us();
            ObsResultSet *res = db_find_by_id(db, oid);
            double t1 = bench_now_us();
            printf("[IdHash] ID=%ld -> %d match(es) in %.2f us\n", oid, res->count, t1 - t0);
            obs_set_print(res, 1);
            obs_set_free(res);
        } else if (strncmp(cmd, "postfix ", 8) == 0) {
            char post[512], err[256];
            if (query_to_postfix(skip_ws(cmd + 8), post, sizeof(post), err, sizeof(err)) == 0) {
                printf("[Postfix] %s\n", post);
            } else {
                printf("[Postfix Error] %s\n", err);
            }
        } else if (strncmp(cmd, "query ", 6) == 0) {
            run_query_and_print(db, skip_ws(cmd + 6), 0);
        } else if (strncmp(cmd, "topk", 4) == 0 && (cmd[4] == '\0' || isspace((unsigned char)cmd[4]))) {
            const char *arg = skip_ws(cmd + 4);
            int k = 10;
            if (*arg) {
                char *endptr = NULL;
                long parsed = strtol(arg, &endptr, 10);
                if (endptr != arg) {
                    k = (int)parsed;
                    arg = skip_ws(endptr);
                }
            }
            if (*arg) {
                run_query_and_print(db, arg, k);
            } else {
                ObsResultSet *all = db_all_records(db);
                double t0 = bench_now_us();
                ObsResultSet *top = db_top_k_signal(all, k);
                double t1 = bench_now_us();
                printf("[MinHeap] Top-%d strongest signals in %.2f us\n", k, t1 - t0);
                obs_set_print(top, k);
                obs_set_free(top);
                obs_set_free(all);
            }
        } else if (strncmp(cmd, "bench", 5) == 0 && (cmd[5] == '\0' || isspace((unsigned char)cmd[5]))) {
            const char *arg = skip_ws(cmd + 5);
            int n = *arg ? atoi(arg) : 0;
            benchmark_run(db, n);
        } else {
            printf("Unknown command: '%s'. Type 'help' for available commands.\n", cmd);
        }
    }

    db_destroy(db);
    return 0;
}
