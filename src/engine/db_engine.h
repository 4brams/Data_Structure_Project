#ifndef SATNOGS_DB_ENGINE_H
#define SATNOGS_DB_ENGINE_H

#include "../ds/avl_tree.h"
#include "../ds/hash_table.h"
#include "../ds/min_heap.h"
#include "../model/observation.h"

/**
 * Central Index Manager (SatnogsDB).
 * Owns canonical Observation records and coordinates all custom indexes:
 *  - sat_index  : Hash Table (Satellite Name -> Observations)
 *  - id_index   : Hash Table (Observation ID -> Observation)
 *  - time_index : AVL Tree   (Start Timestamp -> Observations)
 *  - freq_index : AVL Tree   (Frequency Hz -> Observations)
 */
typedef struct SatnogsDB {
    Observation **records;
    int count;
    int capacity;

    NameHashTable *sat_index;
    IdHashTable *id_index;
    AVLTree *time_index;
    AVLTree *freq_index;
} SatnogsDB;

SatnogsDB *db_create(int hash_buckets);
void db_destroy(SatnogsDB *db);

/* Returns 0 on insert, 1 if duplicate observation_id skipped, -1 on error. */
int db_insert(SatnogsDB *db, const Observation *obs);

ObsResultSet *db_all_records(const SatnogsDB *db);
ObsResultSet *db_find_by_sat(const SatnogsDB *db, const char *satellite_name);
ObsResultSet *db_find_by_id(const SatnogsDB *db, long observation_id);
ObsResultSet *db_range_time(const SatnogsDB *db, double min_t, int min_inc, double max_t, int max_inc);
ObsResultSet *db_range_freq(const SatnogsDB *db, double min_f, int min_inc, double max_f, int max_inc);
ObsResultSet *db_top_k_signal(const ObsResultSet *candidates, int k);

void db_print_stats(const SatnogsDB *db);

#endif /* SATNOGS_DB_ENGINE_H */
