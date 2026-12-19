#include "db_engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

SatnogsDB *db_create(int hash_buckets) {
    if (hash_buckets < 31) hash_buckets = 1021;
    SatnogsDB *db = (SatnogsDB *)calloc(1, sizeof(SatnogsDB));
    if (!db) return NULL;

    db->capacity = 64;
    db->records = (Observation **)malloc((size_t)db->capacity * sizeof(Observation *));
    db->sat_index = name_ht_create(hash_buckets);
    db->id_index = id_ht_create(hash_buckets);
    db->time_index = avl_create();
    db->freq_index = avl_create();

    if (!db->records || !db->sat_index || !db->id_index || !db->time_index || !db->freq_index) {
        db_destroy(db);
        return NULL;
    }
    return db;
}

void db_destroy(SatnogsDB *db) {
    if (!db) return;
    name_ht_free(db->sat_index);
    id_ht_free(db->id_index);
    avl_free(db->time_index);
    avl_free(db->freq_index);
    if (db->records) {
        for (int i = 0; i < db->count; ++i) {
            free(db->records[i]);
        }
        free(db->records);
    }
    free(db);
}

int db_insert(SatnogsDB *db, const Observation *obs) {
    if (!db || !obs) return -1;

    if (id_ht_search(db->id_index, obs->observation_id) != NULL) {
        return 1; /* Skip duplicate observation_id */
    }

    if (db->count >= db->capacity) {
        int new_cap = db->capacity * 2;
        Observation **new_arr = (Observation **)realloc(
            db->records, (size_t)new_cap * sizeof(Observation *)
        );
        if (!new_arr) return -1;
        db->records = new_arr;
        db->capacity = new_cap;
    }

    Observation *copy = (Observation *)malloc(sizeof(Observation));
    if (!copy) return -1;
    memcpy(copy, obs, sizeof(Observation));

    db->records[db->count++] = copy;

    if (name_ht_insert(db->sat_index, copy) != 0 ||
        id_ht_insert(db->id_index, copy) != 0 ||
        avl_insert(db->time_index, copy->start_time, copy) != 0 ||
        avl_insert(db->freq_index, copy->frequency, copy) != 0) {
        return -1;
    }

    return 0;
}

ObsResultSet *db_all_records(const SatnogsDB *db) {
    if (!db) return obs_set_create(8);
    ObsResultSet *set = obs_set_create(db->count > 8 ? db->count : 8);
    if (!set) return NULL;
    for (int i = 0; i < db->count; ++i) {
        obs_set_add(set, db->records[i]);
    }
    return set;
}

ObsResultSet *db_find_by_sat(const SatnogsDB *db, const char *satellite_name) {
    ObsResultSet *res = obs_set_create(16);
    if (!db || !res || !satellite_name) return res;
    name_ht_search(db->sat_index, satellite_name, res);
    return res;
}

ObsResultSet *db_find_by_id(const SatnogsDB *db, long observation_id) {
    ObsResultSet *res = obs_set_create(4);
    if (!db || !res) return res;
    Observation *found = id_ht_search(db->id_index, observation_id);
    if (found) obs_set_add(res, found);
    return res;
}

ObsResultSet *db_range_time(const SatnogsDB *db, double min_t, int min_inc, double max_t, int max_inc) {
    ObsResultSet *res = obs_set_create(16);
    if (!db || !res) return res;
    avl_range_query(db->time_index, min_t, min_inc, max_t, max_inc, res);
    return res;
}

ObsResultSet *db_range_freq(const SatnogsDB *db, double min_f, int min_inc, double max_f, int max_inc) {
    ObsResultSet *res = obs_set_create(16);
    if (!db || !res) return res;
    avl_range_query(db->freq_index, min_f, min_inc, max_f, max_inc, res);
    return res;
}

ObsResultSet *db_top_k_signal(const ObsResultSet *candidates, int k) {
    if (!candidates || k <= 0) return obs_set_create(8);
    MinHeap *heap = min_heap_create(k);
    if (!heap) return NULL;
    for (int i = 0; i < candidates->count; ++i) {
        min_heap_offer(heap, candidates->items[i]);
    }
    ObsResultSet *sorted = min_heap_extract_sorted_desc(heap);
    min_heap_free(heap);
    return sorted;
}

void db_print_stats(const SatnogsDB *db) {
    if (!db) return;
    int sat_used = 0, sat_chain = 0, sat_keys = 0;
    int id_used = 0, id_chain = 0, id_items = 0;
    name_ht_stats(db->sat_index, &sat_used, &sat_chain, &sat_keys);
    id_ht_stats(db->id_index, &id_used, &id_chain, &id_items);

    printf("=== SatnogsDB Index Statistics ===\n");
    printf("  Total Observations : %d\n", db->count);
    printf("  NameHashTable      : keys=%d, buckets=%d, used=%d, max_chain=%d\n",
           sat_keys, db->sat_index->size, sat_used, sat_chain);
    printf("  IdHashTable        : items=%d, buckets=%d, used=%d, max_chain=%d\n",
           id_items, db->id_index->size, id_used, id_chain);
    printf("  Time AVL Tree      : unique_keys=%d, total_records=%d, height=%d\n",
           db->time_index->node_count, db->time_index->total_records, avl_height(db->time_index));
    printf("  Freq AVL Tree      : unique_keys=%d, total_records=%d, height=%d\n",
           db->freq_index->node_count, db->freq_index->total_records, avl_height(db->freq_index));
}
