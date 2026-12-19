#ifndef SATNOGS_HASH_TABLE_H
#define SATNOGS_HASH_TABLE_H

#include "../model/observation.h"

/**
 * Separate-chaining node for Satellite Name -> Observation records.
 */
typedef struct HashNode {
    char satellite_name[100];
    Observation **observations;
    int count;
    int capacity;
    struct HashNode *next;
} HashNode;

typedef struct NameHashTable {
    HashNode **buckets;
    int size;
    int key_count;
} NameHashTable;

/**
 * Separate-chaining node for Observation ID -> Observation record.
 */
typedef struct IdHashNode {
    long observation_id;
    Observation *observation;
    struct IdHashNode *next;
} IdHashNode;

typedef struct IdHashTable {
    IdHashNode **buckets;
    int size;
    int count;
} IdHashTable;

/* Satellite Name Hash Table */
NameHashTable *name_ht_create(int bucket_count);
int name_ht_insert(NameHashTable *ht, Observation *obs);
int name_ht_search(const NameHashTable *ht, const char *satellite_name, ObsResultSet *out);
void name_ht_stats(const NameHashTable *ht, int *used_buckets, int *max_chain, int *total_keys);
void name_ht_free(NameHashTable *ht);

/* Observation ID Hash Table */
IdHashTable *id_ht_create(int bucket_count);
int id_ht_insert(IdHashTable *ht, Observation *obs);
Observation *id_ht_search(const IdHashTable *ht, long observation_id);
void id_ht_stats(const IdHashTable *ht, int *used_buckets, int *max_chain, int *total_items);
void id_ht_free(IdHashTable *ht);

#endif /* SATNOGS_HASH_TABLE_H */
