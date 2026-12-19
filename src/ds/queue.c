#include "queue.h"

#include <stdlib.h>
#include <string.h>

static char *dup_cstr(const char *s) {
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1);
    if (!copy) return NULL;
    memcpy(copy, s, len + 1);
    return copy;
}

Queue *queue_create(void) {
    Queue *q = (Queue *)malloc(sizeof(Queue));
    if (!q) return NULL;
    q->head = NULL;
    q->tail = NULL;
    q->size = 0;
    return q;
}

int queue_enqueue(Queue *q, const char *path) {
    if (!q || !path) return -1;
    QueueNode *node = (QueueNode *)malloc(sizeof(QueueNode));
    if (!node) return -1;
    node->path = dup_cstr(path);
    if (!node->path) {
        free(node);
        return -1;
    }
    node->next = NULL;

    if (q->tail) {
        q->tail->next = node;
    } else {
        q->head = node;
    }
    q->tail = node;
    q->size++;
    return 0;
}

char *queue_dequeue(Queue *q) {
    if (!q || !q->head) return NULL;
    QueueNode *node = q->head;
    char *path = node->path;
    q->head = node->next;
    if (!q->head) {
        q->tail = NULL;
    }
    free(node);
    q->size--;
    return path;
}

int queue_is_empty(const Queue *q) {
    return !q || q->size == 0;
}

int queue_size(const Queue *q) {
    return q ? q->size : 0;
}

void queue_free(Queue *q) {
    if (!q) return;
    while (!queue_is_empty(q)) {
        free(queue_dequeue(q));
    }
    free(q);
}
