#ifndef SATNOGS_QUEUE_H
#define SATNOGS_QUEUE_H

/**
 * FIFO Linked-List Queue for sequential batch importing of HDF5 / TSV files.
 */
typedef struct QueueNode {
    char *path;
    struct QueueNode *next;
} QueueNode;

typedef struct Queue {
    QueueNode *head;
    QueueNode *tail;
    int size;
} Queue;

Queue *queue_create(void);
int queue_enqueue(Queue *q, const char *path);
char *queue_dequeue(Queue *q);
int queue_is_empty(const Queue *q);
int queue_size(const Queue *q);
void queue_free(Queue *q);

#endif /* SATNOGS_QUEUE_H */
