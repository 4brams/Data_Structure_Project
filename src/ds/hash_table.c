#include "hash_table.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* FNV-1a 64-bit string hash */
static uint64_t hash_string(const char *str) {
    uint64_t h = 14695981039346656037ULL;
    for (const unsigned char *p = (const unsigned char *)str; *p; ++p) {
        h ^= (uint64_t)(*p);
        h *= 1099511628211ULL;
    }
    return h;
}

/* SplitMix-style integer hash for Observation IDs */
static uint64_t hash_long(long key) {
    uint64_t x = (uint64_t)key;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    x = x ^ (x >> 31);
    return x;
}

/* NameHashTable  */

static int name_ht_rehash(NameHashTable *ht, int new_size) {
    HashNode **new_buckets = (HashNode **)calloc((size_t)new_size, sizeof(HashNode *));
    if (!new_buckets) return -1;

    for (int i = 0; i < ht->size; ++i) {
        HashNode *cur = ht->buckets[i];
        while (cur) {
            HashNode *next = cur->next;
            int idx = (int)(hash_string(cur->satellite_name) % (uint64_t)new_size);
            cur->next = new_buckets[idx];
            new_buckets[idx] = cur;
            cur = next;
        }
    }
    free(ht->buckets);
    ht->buckets = new_buckets;
    ht->size = new_size;
    return 0;
}

NameHashTable *name_ht_create(int bucket_count) {
    if (bucket_count < 17) bucket_count = 17;
    NameHashTable *ht = (NameHashTable *)malloc(sizeof(NameHashTable));
    if (!ht) return NULL;
    ht->buckets = (HashNode **)calloc((size_t)bucket_count, sizeof(HashNode *));
    if (!ht->buckets) {
        free(ht);
        return NULL;
    }
    ht->size = bucket_count;
    ht->key_count = 0;
    return ht;
}

int name_ht_insert(NameHashTable *ht, Observation *obs) {
    if (!ht || !obs) return -1;

    if ((double)(ht->key_count + 1) / (double)ht->size > 0.75) {
        name_ht_rehash(ht, ht->size * 2 + 1);
    }

    int idx = (int)(hash_string(obs->satellite_name) % (uint64_t)ht->size);
    HashNode *cur = ht->buckets[idx];
    while (cur) {
        if (strcmp(cur->satellite_name, obs->satellite_name) == 0) {
            if (cur->count >= cur->capacity) {
                int new_cap = cur->capacity * 2;
                Observation **new_arr = (Observation **)realloc(
                    cur->observations, (size_t)new_cap * sizeof(Observation *)
                );
                if (!new_arr) return -1;
                cur->observations = new_arr;
                cur->capacity = new_cap;
            }
            cur->observations[cur->count++] = obs;
            return 0;
        }
        cur = cur->next;
    }

    HashNode *node = (HashNode *)malloc(sizeof(HashNode));
    if (!node) return -1;
    strncpy(node->satellite_name, obs->satellite_name, sizeof(node->satellite_name) - 1);
    node->satellite_name[sizeof(node->satellite_name) - 1] = '\0';
    node->capacity = 8;
    node->count = 1;
    node->observations = (Observation **)malloc((size_t)node->capacity * sizeof(Observation *));
    if (!node->observations) {
        free(node);
        return -1;
    }
    node->observations[0] = obs;
    node->next = ht->buckets[idx];
    ht->buckets[idx] = node;
    ht->key_count++;
    return 0;
}

int name_ht_search(const NameHashTable *ht, const char *satellite_name, ObsResultSet *out) {
    if (!ht || !satellite_name || !out) return 0;
    int idx = (int)(hash_string(satellite_name) % (uint64_t)ht->size);
    HashNode *cur = ht->buckets[idx];
    while (cur) {
        if (strcmp(cur->satellite_name, satellite_name) == 0) {
            for (int i = 0; i < cur->count; ++i) {
                obs_set_add(out, cur->observations[i]);
            }
            return cur->count;
        }
        cur = cur->next;
    }
    return 0;
}

void name_ht_stats(const NameHashTable *ht, int *used_buckets, int *max_chain, int *total_keys) {
    int used = 0, max_c = 0;
    if (ht) {
        for (int i = 0; i < ht->size; ++i) {
            if (ht->buckets[i]) {
                used++;
                int chain = 0;
                for (HashNode *c = ht->buckets[i]; c; c = c->next) chain++;
                if (chain > max_c) max_c = chain;
            }
        }
    }
    if (used_buckets) *used_buckets = used;
    if (max_chain) *max_chain = max_c;
    if (total_keys) *total_keys = ht ? ht->key_count : 0;
}

void name_ht_free(NameHashTable *ht) {
    if (!ht) return;
    for (int i = 0; i < ht->size; ++i) {
        HashNode *cur = ht->buckets[i];
        while (cur) {
            HashNode *next = cur->next;
            free(cur->observations);
            free(cur);
            cur = next;
        }
    }
    free(ht->buckets);
    free(ht);
}

/* -------------------- IdHashTable -------------------- */

static int id_ht_rehash(IdHashTable *ht, int new_size) {
    IdHashNode **new_buckets = (IdHashNode **)calloc((size_t)new_size, sizeof(IdHashNode *));
    if (!new_buckets) return -1;

    for (int i = 0; i < ht->size; ++i) {
        IdHashNode *cur = ht->buckets[i];
        while (cur) {
            IdHashNode *next = cur->next;
            int idx = (int)(hash_long(cur->observation_id) % (uint64_t)new_size);
            cur->next = new_buckets[idx];
            new_buckets[idx] = cur;
            cur = next;
        }
    }
    free(ht->buckets);
    ht->buckets = new_buckets;
    ht->size = new_size;
    return 0;
}

IdHashTable *id_ht_create(int bucket_count) {
    if (bucket_count < 17) bucket_count = 17;
    IdHashTable *ht = (IdHashTable *)malloc(sizeof(IdHashTable));
    if (!ht) return NULL;
    ht->buckets = (IdHashNode **)calloc((size_t)bucket_count, sizeof(IdHashNode *));
    if (!ht->buckets) {
        free(ht);
        return NULL;
    }
    ht->size = bucket_count;
    ht->count = 0;
    return ht;
}

int id_ht_insert(IdHashTable *ht, Observation *obs) {
    if (!ht || !obs) return -1;

    if ((double)(ht->count + 1) / (double)ht->size > 0.75) {
        id_ht_rehash(ht, ht->size * 2 + 1);
    }

    int idx = (int)(hash_long(obs->observation_id) % (uint64_t)ht->size);
    IdHashNode *cur = ht->buckets[idx];
    while (cur) {
        if (cur->observation_id == obs->observation_id) {
            cur->observation = obs;
            return 0;
        }
        cur = cur->next;
    }

    IdHashNode *node = (IdHashNode *)malloc(sizeof(IdHashNode));
    if (!node) return -1;
    node->observation_id = obs->observation_id;
    node->observation = obs;
    node->next = ht->buckets[idx];
    ht->buckets[idx] = node;
    ht->count++;
    return 0;
}

Observation *id_ht_search(const IdHashTable *ht, long observation_id) {
    if (!ht) return NULL;
    int idx = (int)(hash_long(observation_id) % (uint64_t)ht->size);
    IdHashNode *cur = ht->buckets[idx];
    while (cur) {
        if (cur->observation_id == observation_id) {
            return cur->observation;
        }
        cur = cur->next;
    }
    return NULL;
}

void id_ht_stats(const IdHashTable *ht, int *used_buckets, int *max_chain, int *total_items) {
    int used = 0, max_c = 0;
    if (ht) {
        for (int i = 0; i < ht->size; ++i) {
            if (ht->buckets[i]) {
                used++;
                int chain = 0;
                for (IdHashNode *c = ht->buckets[i]; c; c = c->next) chain++;
                if (chain > max_c) max_c = chain;
            }
        }
    }
    if (used_buckets) *used_buckets = used;
    if (max_chain) *max_chain = max_c;
    if (total_items) *total_items = ht ? ht->count : 0;
}

void id_ht_free(IdHashTable *ht) {
    if (!ht) return;
    for (int i = 0; i < ht->size; ++i) {
        IdHashNode *cur = ht->buckets[i];
        while (cur) {
            IdHashNode *next = cur->next;
            free(cur);
            cur = next;
        }
    }
    free(ht->buckets);
    free(ht);
}
