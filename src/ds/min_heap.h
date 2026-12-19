#ifndef SATNOGS_MIN_HEAP_H
#define SATNOGS_MIN_HEAP_H

#include "../model/observation.h"

/**
 * Fixed-capacity Size-K Min Heap keyed by Observation::signal_strength.
 * Keeps the K strongest signals in O(N log K) time and O(K) space.
 */
typedef struct MinHeap {
    Observation **data;
    int size;
    int capacity;
} MinHeap;

MinHeap *min_heap_create(int k);
void min_heap_offer(MinHeap *heap, Observation *obs);
ObsResultSet *min_heap_extract_sorted_desc(MinHeap *heap);
void min_heap_free(MinHeap *heap);

#endif /* SATNOGS_MIN_HEAP_H */
