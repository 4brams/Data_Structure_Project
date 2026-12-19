#include "avl_tree.h"

#include <math.h>
#include <stdlib.h>

#define AVL_KEY_EPS 1e-6

static int node_height(const AVLNode *n) {
    return n ? n->height : 0;
}

static int max_int(int a, int b) {
    return a > b ? a : b;
}

static void update_height(AVLNode *n) {
    if (n) {
        n->height = 1 + max_int(node_height(n->left), node_height(n->right));
    }
}

static int balance_factor(const AVLNode *n) {
    return n ? node_height(n->left) - node_height(n->right) : 0;
}

static AVLNode *rotate_right(AVLNode *y) {
    AVLNode *x = y->left;
    AVLNode *t2 = x->right;
    x->right = y;
    y->left = t2;
    update_height(y);
    update_height(x);
    return x;
}

static AVLNode *rotate_left(AVLNode *x) {
    AVLNode *y = x->right;
    AVLNode *t2 = y->left;
    y->left = x;
    x->right = t2;
    update_height(x);
    update_height(y);
    return y;
}

static int append_record_to_node(AVLNode *node, Observation *obs) {
    AVLListNode *ln = (AVLListNode *)malloc(sizeof(AVLListNode));
    if (!ln) return -1;
    ln->obs = obs;
    ln->next = node->records;
    node->records = ln;
    node->record_count++;
    return 0;
}

static AVLNode *create_avl_node(double key, Observation *obs) {
    AVLNode *n = (AVLNode *)malloc(sizeof(AVLNode));
    if (!n) return NULL;
    n->key = key;
    n->records = NULL;
    n->record_count = 0;
    n->height = 1;
    n->left = NULL;
    n->right = NULL;
    if (append_record_to_node(n, obs) != 0) {
        free(n);
        return NULL;
    }
    return n;
}

static AVLNode *avl_insert_node(AVLTree *tree, AVLNode *node, double key, Observation *obs, int *ok) {
    if (!node) {
        AVLNode *created = create_avl_node(key, obs);
        if (!created) {
            *ok = -1;
            return NULL;
        }
        tree->node_count++;
        tree->total_records++;
        return created;
    }

    if (fabs(key - node->key) <= AVL_KEY_EPS) {
        if (append_record_to_node(node, obs) != 0) {
            *ok = -1;
        } else {
            tree->total_records++;
        }
        return node;
    }

    if (key < node->key) {
        node->left = avl_insert_node(tree, node->left, key, obs, ok);
    } else {
        node->right = avl_insert_node(tree, node->right, key, obs, ok);
    }

    if (*ok != 0) return node;

    update_height(node);
    int bf = balance_factor(node);

    /* Left-Left */
    if (bf > 1 && key < node->left->key) {
        return rotate_right(node);
    }
    /* Right-Right */
    if (bf < -1 && key > node->right->key) {
        return rotate_left(node);
    }
    /* Left-Right */
    if (bf > 1 && key > node->left->key) {
        node->left = rotate_left(node->left);
        return rotate_right(node);
    }
    /* Right-Left */
    if (bf < -1 && key < node->right->key) {
        node->right = rotate_right(node->right);
        return rotate_left(node);
    }

    return node;
}

AVLTree *avl_create(void) {
    AVLTree *tree = (AVLTree *)malloc(sizeof(AVLTree));
    if (!tree) return NULL;
    tree->root = NULL;
    tree->node_count = 0;
    tree->total_records = 0;
    return tree;
}

int avl_insert(AVLTree *tree, double key, Observation *obs) {
    if (!tree || !obs) return -1;
    int ok = 0;
    tree->root = avl_insert_node(tree, tree->root, key, obs, &ok);
    return ok;
}

static void range_traverse(
    const AVLNode *node,
    double min_key,
    int min_inclusive,
    double max_key,
    int max_inclusive,
    ObsResultSet *out,
    int *matched
) {
    if (!node) return;

    if (node->key > min_key - AVL_KEY_EPS) {
        range_traverse(node->left, min_key, min_inclusive, max_key, max_inclusive, out, matched);
    }

    int ge_min = min_inclusive ? (node->key >= min_key - AVL_KEY_EPS) : (node->key > min_key + AVL_KEY_EPS);
    int le_max = max_inclusive ? (node->key <= max_key + AVL_KEY_EPS) : (node->key < max_key - AVL_KEY_EPS);

    if (ge_min && le_max) {
        for (const AVLListNode *ln = node->records; ln; ln = ln->next) {
            obs_set_add(out, ln->obs);
            (*matched)++;
        }
    }

    if (node->key < max_key + AVL_KEY_EPS) {
        range_traverse(node->right, min_key, min_inclusive, max_key, max_inclusive, out, matched);
    }
}

int avl_range_query(
    const AVLTree *tree,
    double min_key,
    int min_inclusive,
    double max_key,
    int max_inclusive,
    ObsResultSet *out
) {
    if (!tree || !out || min_key > max_key + AVL_KEY_EPS) return 0;
    int matched = 0;
    range_traverse(tree->root, min_key, min_inclusive, max_key, max_inclusive, out, &matched);
    return matched;
}

int avl_exact_query(const AVLTree *tree, double key, ObsResultSet *out) {
    return avl_range_query(tree, key, 1, key, 1, out);
}

int avl_height(const AVLTree *tree) {
    return tree ? node_height(tree->root) : 0;
}

static void free_avl_nodes(AVLNode *node) {
    if (!node) return;
    free_avl_nodes(node->left);
    free_avl_nodes(node->right);
    AVLListNode *ln = node->records;
    while (ln) {
        AVLListNode *next = ln->next;
        free(ln);
        ln = next;
    }
    free(node);
}

void avl_free(AVLTree *tree) {
    if (!tree) return;
    free_avl_nodes(tree->root);
    free(tree);
}
