#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>
#include <unistd.h>

struct Observation {
    long observation_id;

    double start_time;
    double end_time;

    char file_path[300];
}Observations;

struct HashNode {
    char satellite_name[100];

    struct Observation *observations;

    int count;
    int capacity;

    struct HashNode *next;
}HashNode;

struct HashTable {
    struct HashNode **buckets;
    int size;
}HashTable;
