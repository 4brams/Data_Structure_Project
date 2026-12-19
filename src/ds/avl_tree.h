#ifndef SATNOGS_AVL_TREE_H
#define SATNOGS_AVL_TREE_H

#include "../model/observation.h"

/**
 * Linked-list node storing multiple observations sharing the same AVL key
 * (duplicate timestamps or duplicate frequencies).
 */
typedef struct AVLListNode {
    Observation *obs;
    struct AVLListNode *next;
} AVLListNode;

typedef struct AVLNode {
    double key;
    AVLListNode *records;
    int record_count;
    int height;
    struct AVLNode *left;
    struct AVLNode *right;
} AVLNode;

typedef struct AVLTree {
    AVLNode *root;
    int node_count;
    int total_records;
} AVLTree;

AVLTree *avl_create(void);
int avl_insert(AVLTree *tree, double key, Observation *obs);
int avl_range_query(
    const AVLTree *tree,
    double min_key,
    int min_inclusive,
    double max_key,
    int max_inclusive,
    ObsResultSet *out
);
int avl_exact_query(const AVLTree *tree, double key, ObsResultSet *out);
int avl_height(const AVLTree *tree);
void avl_free(AVLTree *tree);

#endif /* SATNOGS_AVL_TREE_H */
