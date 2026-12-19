#include "ext_benchmark.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
double bench_now_us(void) {
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER counter;
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    QueryPerformanceCounter(&counter);
    return ((double)counter.QuadPart * 1e6) / (double)freq.QuadPart;
}
#else
#include <time.h>
double bench_now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}
#endif

static int cmp_obs_signal_desc(const void *pa, const void *pb) {
    const Observation *a = *(const Observation *const *)pa;
    const Observation *b = *(const Observation *const *)pb;
    if (a->signal_strength > b->signal_strength) return -1;
    if (a->signal_strength < b->signal_strength) return 1;
    return 0;
}

static SatnogsDB *create_synthetic_db(int n) {
    static const char *sats[] = {
        "PEARL-1B", "PEARL-1C", "NOAA-19", "NOAA-18", "METEOR-M2",
        "ISS", "FUNCUBE-1", "AO-91", "SO-50", "BUGSAT-1"
    };
    static const double freqs[] = {
        401617700.0, 401650000.0, 137100000.0, 137912500.0, 137900000.0,
        145800000.0, 145935000.0, 145960000.0, 436795000.0, 437445000.0
    };

    SatnogsDB *sim = db_create(n > 1024 ? n * 2 + 1 : 1021);
    if (!sim) return NULL;

    unsigned int seed = 20261219u;
    for (int i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        int sat_idx = (int)(seed % 10u);

        Observation obs;
        memset(&obs, 0, sizeof(obs));
        obs.observation_id = 15000000L + i;
        snprintf(obs.satellite_name, sizeof(obs.satellite_name), "%s", sats[sat_idx]);
        obs.start_time = 1794000000.0 + (double)((i / 3) * 600); /* Deliberate duplicate timestamps */
        obs.end_time = obs.start_time + 500.0;
        obs.frequency = freqs[sat_idx] + (double)((i % 5) * 1000);
        obs.signal_strength = -110.0 + (double)(seed % 5000u) / 100.0;
        obs.signal_mean = obs.signal_strength - 12.0;
        snprintf(obs.start_time_iso, sizeof(obs.start_time_iso), "2026-11-10T14:10:10Z");
        snprintf(obs.file_path, sizeof(obs.file_path), "/data/sim_%ld.h5", obs.observation_id);
        db_insert(sim, &obs);
    }
    return sim;
}

/* Optional SQLite / Redis C hooks for open-source integration */
#ifdef USE_SQLITE
#include <sqlite3.h>
static void run_optional_sqlite_bench(const SatnogsDB *db, const char *target_sat) {
    sqlite3 *conn = NULL;
    if (sqlite3_open(":memory:", &conn) != SQLITE_OK) return;
    sqlite3_exec(conn,
        "CREATE TABLE obs(id INTEGER PRIMARY KEY, sat TEXT, t REAL, f REAL, sig REAL);"
        "CREATE INDEX idx_sat ON obs(sat);", NULL, NULL, NULL);
    sqlite3_stmt *ins = NULL;
    sqlite3_prepare_v2(conn, "INSERT INTO obs VALUES(?,?,?,?,?);", -1, &ins, NULL);
    sqlite3_exec(conn, "BEGIN;", NULL, NULL, NULL);
    for (int i = 0; i < db->count; ++i) {
        sqlite3_bind_int64(ins, 1, db->records[i]->observation_id);
        sqlite3_bind_text(ins, 2, db->records[i]->satellite_name, -1, SQLITE_STATIC);
        sqlite3_bind_double(ins, 3, db->records[i]->start_time);
        sqlite3_bind_double(ins, 4, db->records[i]->frequency);
        sqlite3_bind_double(ins, 5, db->records[i]->signal_strength);
        sqlite3_step(ins);
        sqlite3_reset(ins);
    }
    sqlite3_exec(conn, "COMMIT;", NULL, NULL, NULL);
    sqlite3_finalize(ins);

    double t0 = bench_now_us();
    sqlite3_stmt *q = NULL;
    sqlite3_prepare_v2(conn, "SELECT id FROM obs WHERE sat=?;", -1, &q, NULL);
    sqlite3_bind_text(q, 1, target_sat, -1, SQLITE_STATIC);
    int rows = 0;
    while (sqlite3_step(q) == SQLITE_ROW) rows++;
    double t1 = bench_now_us();
    sqlite3_finalize(q);
    sqlite3_close(conn);
    printf("  [SQLite C API]   sat=%s -> %d rows in %.2f us\n", target_sat, rows, t1 - t0);
}
#endif

#ifdef USE_REDIS
#include <hiredis/hiredis.h>
static void run_optional_redis_note(void) {
    printf("  [Redis hiredis]  Compiled with USE_REDIS=1 (connects to 127.0.0.1:6379).\n");
}
#endif

void benchmark_run(const SatnogsDB *db, int synthetic_count) {
    SatnogsDB *owned_sim = NULL;
    const SatnogsDB *target = db;

    if (synthetic_count > 0) {
        printf("[Benchmark] Generating %d synthetic observations...\n", synthetic_count);
        double gen0 = bench_now_us();
        owned_sim = create_synthetic_db(synthetic_count);
        double gen1 = bench_now_us();
        if (!owned_sim) {
            fprintf(stderr, "[Benchmark] Failed to allocate synthetic DB.\n");
            return;
        }
        printf("[Benchmark] Indexed %d records in %.2f ms\n",
               owned_sim->count, (gen1 - gen0) / 1000.0);
        target = owned_sim;
    }

    if (!target || target->count == 0) {
        printf("[Benchmark] Database is empty. Import records or run 'bench 10000'.\n");
        db_destroy(owned_sim);
        return;
    }

    const Observation *sample = target->records[target->count / 2];
    const char *target_sat = sample->satellite_name;
    long target_id = sample->observation_id;
    double t_min = sample->start_time - 3600.0;
    double t_max = sample->start_time + 3600.0;
    double f_min = sample->frequency - 10000.0;
    double f_max = sample->frequency + 10000.0;

    printf("=== Performance Benchmark (N = %d records) ===\n", target->count);

    /* 1. Satellite Name: Hash Table vs Linear Scan */
    double t0 = bench_now_us();
    ObsResultSet *r_hash_sat = db_find_by_sat(target, target_sat);
    double t1 = bench_now_us();

    double s0 = bench_now_us();
    ObsResultSet *r_scan_sat = obs_set_create(16);
    for (int i = 0; i < target->count; ++i) {
        if (strcmp(target->records[i]->satellite_name, target_sat) == 0) {
            obs_set_add(r_scan_sat, target->records[i]);
        }
    }
    double s1 = bench_now_us();
    printf("  1) Satellite '%s': Hash=%.2f us (%d hits) vs LinearScan=%.2f us (%d hits)\n",
           target_sat, t1 - t0, r_hash_sat->count, s1 - s0, r_scan_sat->count);
    obs_set_free(r_hash_sat);
    obs_set_free(r_scan_sat);

    /* 2. Observation ID: Hash Table vs Linear Scan */
    t0 = bench_now_us();
    ObsResultSet *r_hash_id = db_find_by_id(target, target_id);
    t1 = bench_now_us();

    s0 = bench_now_us();
    Observation *found_scan = NULL;
    for (int i = 0; i < target->count; ++i) {
        if (target->records[i]->observation_id == target_id) {
            found_scan = target->records[i];
            break;
        }
    }
    s1 = bench_now_us();
    printf("  2) Observation ID %ld: IdHash=%.2f us (%d hit) vs LinearScan=%.2f us (%d hit)\n",
           target_id, t1 - t0, r_hash_id->count, s1 - s0, found_scan ? 1 : 0);
    obs_set_free(r_hash_id);

    /* 3. Timestamp Range: AVL Tree vs Linear Scan */
    t0 = bench_now_us();
    ObsResultSet *r_avl_t = db_range_time(target, t_min, 1, t_max, 1);
    t1 = bench_now_us();

    s0 = bench_now_us();
    ObsResultSet *r_scan_t = obs_set_create(16);
    for (int i = 0; i < target->count; ++i) {
        double st = target->records[i]->start_time;
        if (st >= t_min && st <= t_max) obs_set_add(r_scan_t, target->records[i]);
    }
    s1 = bench_now_us();
    printf("  3) Time Range: AVL=%.2f us (%d hits) vs LinearScan=%.2f us (%d hits)\n",
           t1 - t0, r_avl_t->count, s1 - s0, r_scan_t->count);
    obs_set_free(r_avl_t);
    obs_set_free(r_scan_t);

    /* 4. Frequency Range: AVL Tree vs Linear Scan */
    t0 = bench_now_us();
    ObsResultSet *r_avl_f = db_range_freq(target, f_min, 1, f_max, 1);
    t1 = bench_now_us();

    s0 = bench_now_us();
    ObsResultSet *r_scan_f = obs_set_create(16);
    for (int i = 0; i < target->count; ++i) {
        double fq = target->records[i]->frequency;
        if (fq >= f_min && fq <= f_max) obs_set_add(r_scan_f, target->records[i]);
    }
    s1 = bench_now_us();
    printf("  4) Freq Range: AVL=%.2f us (%d hits) vs LinearScan=%.2f us (%d hits)\n",
           t1 - t0, r_avl_f->count, s1 - s0, r_scan_f->count);
    obs_set_free(r_avl_f);
    obs_set_free(r_scan_f);

    /* 5. Top-10 Signal Strength: Size-K Min Heap vs Full qsort */
    ObsResultSet *all = db_all_records(target);
    t0 = bench_now_us();
    ObsResultSet *r_heap = db_top_k_signal(all, 10);
    t1 = bench_now_us();

    ObsResultSet *all_copy = obs_set_clone(all);
    s0 = bench_now_us();
    qsort(all_copy->items, (size_t)all_copy->count, sizeof(Observation *), cmp_obs_signal_desc);
    s1 = bench_now_us();
    printf("  5) Top-10 Signal: MinHeap=%.2f us vs Full qsort=%.2f us\n", t1 - t0, s1 - s0);
    obs_set_free(r_heap);
    obs_set_free(all_copy);
    obs_set_free(all);

#ifdef USE_SQLITE
    run_optional_sqlite_bench(target, target_sat);
#endif
#ifdef USE_REDIS
    run_optional_redis_note();
#endif

    db_destroy(owned_sim);
}
