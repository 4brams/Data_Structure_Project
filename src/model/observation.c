#include "observation.h"

#include <stdio.h>
#include <stdlib.h>

static int cmp_obs_ptr_by_id(const void *pa, const void *pb) {
    const Observation *a = *(const Observation *const *)pa;
    const Observation *b = *(const Observation *const *)pb;
    if (a->observation_id < b->observation_id) return -1;
    if (a->observation_id > b->observation_id) return 1;
    return 0;
}

ObsResultSet *obs_set_create(int initial_cap) {
    ObsResultSet *set = (ObsResultSet *)malloc(sizeof(ObsResultSet));
    if (!set) return NULL;
    if (initial_cap < 8) initial_cap = 8;
    set->items = (Observation **)malloc((size_t)initial_cap * sizeof(Observation *));
    if (!set->items) {
        free(set);
        return NULL;
    }
    set->count = 0;
    set->capacity = initial_cap;
    return set;
}

void obs_set_free(ObsResultSet *set) {
    if (!set) return;
    free(set->items);
    free(set);
}

int obs_set_add(ObsResultSet *set, Observation *obs) {
    if (!set || !obs) return -1;
    if (set->count >= set->capacity) {
        int new_cap = set->capacity * 2;
        Observation **new_items = (Observation **)realloc(
            set->items, (size_t)new_cap * sizeof(Observation *)
        );
        if (!new_items) return -1;
        set->items = new_items;
        set->capacity = new_cap;
    }
    set->items[set->count++] = obs;
    return 0;
}

void obs_set_deduplicate(ObsResultSet *set) {
    if (!set || set->count <= 1) return;
    qsort(set->items, (size_t)set->count, sizeof(Observation *), cmp_obs_ptr_by_id);
    int write_idx = 1;
    for (int i = 1; i < set->count; ++i) {
        if (set->items[i]->observation_id != set->items[write_idx - 1]->observation_id) {
            set->items[write_idx++] = set->items[i];
        }
    }
    set->count = write_idx;
}

ObsResultSet *obs_set_clone(const ObsResultSet *src) {
    if (!src) return obs_set_create(8);
    ObsResultSet *copy = obs_set_create(src->count > 8 ? src->count : 8);
    if (!copy) return NULL;
    for (int i = 0; i < src->count; ++i) {
        if (obs_set_add(copy, src->items[i]) != 0) {
            obs_set_free(copy);
            return NULL;
        }
    }
    return copy;
}

ObsResultSet *obs_set_intersect(const ObsResultSet *a, const ObsResultSet *b) {
    ObsResultSet *res = obs_set_create(16);
    if (!res) return NULL;
    if (!a || !b || a->count == 0 || b->count == 0) return res;

    ObsResultSet *sa = obs_set_clone(a);
    ObsResultSet *sb = obs_set_clone(b);
    if (!sa || !sb) {
        obs_set_free(sa);
        obs_set_free(sb);
        obs_set_free(res);
        return NULL;
    }

    obs_set_deduplicate(sa);
    obs_set_deduplicate(sb);

    int i = 0, j = 0;
    while (i < sa->count && j < sb->count) {
        long ida = sa->items[i]->observation_id;
        long idb = sb->items[j]->observation_id;
        if (ida == idb) {
            obs_set_add(res, sa->items[i]);
            i++;
            j++;
        } else if (ida < idb) {
            i++;
        } else {
            j++;
        }
    }

    obs_set_free(sa);
    obs_set_free(sb);
    return res;
}

ObsResultSet *obs_set_union(const ObsResultSet *a, const ObsResultSet *b) {
    int cap = (a ? a->count : 0) + (b ? b->count : 0);
    ObsResultSet *res = obs_set_create(cap > 8 ? cap : 8);
    if (!res) return NULL;

    if (a) {
        for (int i = 0; i < a->count; ++i) {
            obs_set_add(res, a->items[i]);
        }
    }
    if (b) {
        for (int i = 0; i < b->count; ++i) {
            obs_set_add(res, b->items[i]);
        }
    }
    obs_set_deduplicate(res);
    return res;
}

ObsResultSet *obs_set_difference(const ObsResultSet *universe, const ObsResultSet *exclude) {
    ObsResultSet *res = obs_set_create(16);
    if (!res) return NULL;
    if (!universe || universe->count == 0) return res;
    if (!exclude || exclude->count == 0) {
        obs_set_free(res);
        ObsResultSet *copy = obs_set_clone(universe);
        obs_set_deduplicate(copy);
        return copy;
    }

    ObsResultSet *su = obs_set_clone(universe);
    ObsResultSet *se = obs_set_clone(exclude);
    if (!su || !se) {
        obs_set_free(su);
        obs_set_free(se);
        obs_set_free(res);
        return NULL;
    }

    obs_set_deduplicate(su);
    obs_set_deduplicate(se);

    int i = 0, j = 0;
    while (i < su->count && j < se->count) {
        long idu = su->items[i]->observation_id;
        long ide = se->items[j]->observation_id;
        if (idu < ide) {
            obs_set_add(res, su->items[i]);
            i++;
        } else if (idu == ide) {
            i++;
            j++;
        } else {
            j++;
        }
    }
    while (i < su->count) {
        obs_set_add(res, su->items[i++]);
    }

    obs_set_free(su);
    obs_set_free(se);
    return res;
}

void obs_print_row(const Observation *obs) {
    if (!obs) return;
    printf("  ID=%-10ld | Sat=%-16s | Freq=%11.0f Hz | Time=%s (%.0f..%.0f) | Peak=%7.2f dB | HDF5=%s\n",
           obs->observation_id,
           obs->satellite_name,
           obs->frequency,
           obs->start_time_iso[0] ? obs->start_time_iso : "N/A",
           obs->start_time,
           obs->end_time,
           obs->signal_strength,
           obs->file_path);
}

void obs_set_print(const ObsResultSet *set, int limit) {
    if (!set || set->count == 0) {
        printf("  (0 matching records)\n");
        return;
    }
    int to_show = (limit > 0 && limit < set->count) ? limit : set->count;
    for (int i = 0; i < to_show; ++i) {
        obs_print_row(set->items[i]);
    }
    if (to_show < set->count) {
        printf("  ... and %d more record(s) (total %d)\n", set->count - to_show, set->count);
    }
}
