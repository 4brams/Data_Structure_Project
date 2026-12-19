#include "adapters/importer.h"
#include "ds/avl_tree.h"
#include "ds/hash_table.h"
#include "ds/min_heap.h"
#include "ds/queue.h"
#include "ds/stack.h"
#include "engine/db_engine.h"
#include "engine/query_engine.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Observation make_obs(long id, const char *sat, double t, double freq, double sig, const char *path) {
    Observation o;
    memset(&o, 0, sizeof(o));
    o.observation_id = id;
    snprintf(o.satellite_name, sizeof(o.satellite_name), "%s", sat);
    o.start_time = t;
    o.end_time = t + 300.0;
    o.frequency = freq;
    o.signal_strength = sig;
    o.signal_mean = sig - 10.0;
    snprintf(o.start_time_iso, sizeof(o.start_time_iso), "2026-11-10T14:10:10Z");
    snprintf(o.file_path, sizeof(o.file_path), "%s", path);
    return o;
}

static void test_hash_tables(void) {
    printf("[Test] Hash Tables (Separate Chaining + Dual Index)... ");
    SatnogsDB *db = db_create(5); /* Small bucket count to force hash collisions */
    assert(db != NULL);

    Observation o1 = make_obs(101, "PEARL-1B", 1000.0, 401e6, -70.0, "/h5/101.h5");
    Observation o2 = make_obs(102, "PEARL-1B", 1200.0, 401e6, -65.0, "/h5/102.h5");
    Observation o3 = make_obs(103, "NOAA-19", 1400.0, 137e6, -80.0, "/h5/103.h5");
    Observation o4 = make_obs(104, "ISS", 1600.0, 145e6, -55.0, "/h5/104.h5");

    assert(db_insert(db, &o1) == 0);
    assert(db_insert(db, &o2) == 0);
    assert(db_insert(db, &o3) == 0);
    assert(db_insert(db, &o4) == 0);
    assert(db_insert(db, &o1) == 1); /* Duplicate ID skipped */
    assert(db->count == 4);

    ObsResultSet *pearl = db_find_by_sat(db, "PEARL-1B");
    assert(pearl->count == 2);
    obs_set_free(pearl);

    ObsResultSet *by_id = db_find_by_id(db, 103);
    assert(by_id->count == 1);
    assert(strcmp(by_id->items[0]->satellite_name, "NOAA-19") == 0);
    obs_set_free(by_id);

    ObsResultSet *miss = db_find_by_sat(db, "NONEXISTENT");
    assert(miss->count == 0);
    obs_set_free(miss);

    db_destroy(db);
    printf("PASS\n");
}

static void test_avl_duplicate_keys_and_balance(void) {
    printf("[Test] AVL Tree (Balancing + Duplicate Keys Linked List)... ");
    SatnogsDB *db = db_create(31);
    assert(db != NULL);

    /* Insert 100 ascending timestamps with deliberate duplicate keys (every 2 records share timestamp) */
    for (int i = 0; i < 100; ++i) {
        double ts = 1000.0 + (double)(i / 2) * 10.0;
        Observation o = make_obs(2000 + i, "SAT-TEST", ts, 400e6 + (i % 5) * 1e3, -90.0 + i * 0.1, "/h5/test.h5");
        assert(db_insert(db, &o) == 0);
    }

    assert(db->time_index->node_count == 50);
    assert(db->time_index->total_records == 100);
    assert(avl_height(db->time_index) <= 8); /* O(log 50) balanced height */

    ObsResultSet *r = db_range_time(db, 1020.0, 1, 1040.0, 1); /* keys 1020, 1030, 1040 -> 6 records */
    assert(r->count == 6);
    obs_set_free(r);

    db_destroy(db);
    printf("PASS\n");
}

static void test_stack_and_query_engine(void) {
    printf("[Test] Stack Shunting-yard + Query Engine (AND/OR/NOT)... ");
    char postfix[512], err[256];
    assert(query_to_postfix("A AND (B OR C)", postfix, sizeof(postfix), err, sizeof(err)) == 0);
    assert(strcmp(postfix, "A B C OR AND") == 0);

    SatnogsDB *db = db_create(31);
    Observation o1 = make_obs(1, "PEARL-1B", 1000.0, 401617700.0, -73.5, "/h5/1.h5");
    Observation o2 = make_obs(2, "PEARL-1B", 2000.0, 137100000.0, -82.0, "/h5/2.h5");
    Observation o3 = make_obs(3, "NOAA-19", 1500.0, 401617700.0, -68.0, "/h5/3.h5");
    Observation o4 = make_obs(4, "ISS", 3000.0, 145800000.0, -95.0, "/h5/4.h5");
    db_insert(db, &o1);
    db_insert(db, &o2);
    db_insert(db, &o3);
    db_insert(db, &o4);

    QueryPlanInfo info;
    ObsResultSet *r1 = query_execute(db, "(sat=PEARL-1B OR sat=NOAA-19) AND freq>=400M", &info);
    assert(r1 != NULL);
    assert(r1->count == 2); /* IDs 1 and 3 */
    assert(info.used_hash_index == 1);
    assert(info.used_avl_index == 1);
    obs_set_free(r1);

    ObsResultSet *r2 = query_execute(db, "sat=PEARL-1B AND NOT time>=1500", &info);
    assert(r2 != NULL);
    assert(r2->count == 1);
    assert(r2->items[0]->observation_id == 1);
    obs_set_free(r2);

    ObsResultSet *bad = query_execute(db, "(sat=PEARL-1B AND", &info);
    assert(bad == NULL);
    assert(strlen(info.error_msg) > 0);

    db_destroy(db);
    printf("PASS\n");
}

static void test_min_heap_top_k(void) {
    printf("[Test] Size-K Min Heap Top-K Signals... ");
    SatnogsDB *db = db_create(31);
    for (int i = 0; i < 50; ++i) {
        Observation o = make_obs(500 + i, "SAT-X", 1000.0 + i, 400e6, -100.0 + i, "/h5/x.h5");
        db_insert(db, &o);
    }

    ObsResultSet *all = db_all_records(db);
    ObsResultSet *top5 = db_top_k_signal(all, 5);
    assert(top5->count == 5);
    assert(fabs(top5->items[0]->signal_strength - (-51.0)) < 1e-6);
    assert(fabs(top5->items[4]->signal_strength - (-55.0)) < 1e-6);

    obs_set_free(top5);
    obs_set_free(all);
    db_destroy(db);
    printf("PASS\n");
}

static void test_queue_and_real_h5_import(void) {
    printf("[Test] Queue Batch Import + Real HDF5 Integration... ");
    SatnogsDB *db = db_create(31);
    Queue *q = queue_create();
    queue_enqueue(q, "../95788349-52e7-4b54-9c05-60d8722b9ca1.h5");

    int added = import_batch_queue(db, q);
    queue_free(q);

    assert(added == 1);
    assert(db->count == 1);

    ObsResultSet *res = db_find_by_sat(db, "PEARL-1B");
    assert(res->count == 1);
    assert(res->items[0]->observation_id == 15398778L);
    obs_set_free(res);

    ObsResultSet *by_id = db_find_by_id(db, 15398778L);
    assert(by_id->count == 1);
    obs_set_free(by_id);

    db_destroy(db);
    printf("PASS\n");
}

int main(void) {
    test_hash_tables();
    test_avl_duplicate_keys_and_balance();
    test_stack_and_query_engine();
    test_min_heap_top_k();
    test_queue_and_real_h5_import();
    printf("\nAll unit & integration tests passed!\n");
    return 0;
}
