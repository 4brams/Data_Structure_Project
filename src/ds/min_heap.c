#include "min_heap.h"

#include <stdlib.h>

static void swap_obs(Observation **a, Observation **b) {
    Observation *tmp = *a;
    *a = *b;
    *b = tmp;
}

static void sift_up(MinHeap *heap, int idx) {
    while (idx > 0) {
        int parent = (idx - 1) / 2;
        if (heap->data[idx]->signal_strength < heap->data[parent]->signal_strength) {
            swap_obs(&heap->data[idx], &heap->data[parent]);
            idx = parent;
        } else {
            break;
        }
    }
}

static void sift_down(MinHeap *heap, int idx) {
    while (1) {
        int left = 2 * idx + 1;
        int right = 2 * idx + 2;
        int smallest = idx;

        if (left < heap->size &&
            heap->data[left]->signal_strength < heap->data[smallest]->signal_strength) {
            smallest = left;
        }
        if (right < heap->size &&
            heap->data[right]->signal_strength < heap->data[smallest]->signal_strength) {
            smallest = right;
        }
        if (smallest != idx) {
            swap_obs(&heap->data[idx], &heap->data[smallest]);
            idx = smallest;
        } else {
            break;
        }
    }
}

MinHeap *min_heap_create(int k) {
    if (k <= 0) return NULL;
    MinHeap *heap = (MinHeap *)malloc(sizeof(MinHeap));
    if (!heap) return NULL;
    heap->data = (Observation **)malloc((size_t)k * sizeof(Observation *));
    if (!heap->data) {
        free(heap);
        return NULL;
    }
    heap->size = 0;
    heap->capacity = k;
    return heap;
}

void min_heap_offer(MinHeap *heap, Observation *obs) {
    if (!heap || !obs) return;

    if (heap->size < heap->capacity) {
        heap->data[heap->size] = obs;
        sift_up(heap, heap->size);
        heap->size++;
    } else if (obs->signal_strength > heap->data[0]->signal_strength) {
        heap->data[0] = obs;
        sift_down(heap, 0);
    }
}

ObsResultSet *min_heap_extract_sorted_desc(MinHeap *heap) {
    if (!heap) return obs_set_create(8);
    int n = heap->size;
    ObsResultSet *out = obs_set_create(n > 8 ? n : 8);
    if (!out) return NULL;

    /* Pop min repeatedly, then reverse to get descending (strongest first). */
    while (heap->size > 0) {
        obs_set_add(out, heap->data[0]);
        heap->data[0] = heap->data[heap->size - 1];
        heap->size--;
        if (heap->size > 0) {
            sift_down(heap, 0);
        }
    }

    for (int i = 0; i < out->count / 2; ++i) {
        swap_obs(&out->items[i], &out->items[out->count - 1 - i]);
    }
    return out;
}

void min_heap_free(MinHeap *heap) {
    if (!heap) return;
    free(heap->data);
    free(heap);
}
