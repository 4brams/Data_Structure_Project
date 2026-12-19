#ifndef SATNOGS_EXT_BENCHMARK_H
#define SATNOGS_EXT_BENCHMARK_H

#include "../engine/db_engine.h"

/**
 * High-resolution monotonic wall-clock timer in microseconds.
 */
double bench_now_us(void);

/**
 * Compare custom indexes (Hash Table, AVL Tree, Size-K Min Heap)
 * against O(N) linear scan and O(N log N) full sort.
 * If synthetic_count > 0, builds an isolated temporary dataset of that size.
 * If synthetic_count == 0, benchmarks on the currently loaded db.
 */
void benchmark_run(const SatnogsDB *db, int synthetic_count);

#endif /* SATNOGS_EXT_BENCHMARK_H */
