#ifndef SATNOGS_OBSERVATION_H
#define SATNOGS_OBSERVATION_H

#include <stddef.h>

/**
 * Core observation record extracted from a SatNOGS HDF5 file.
 * Owned by SatnogsDB; all indexes hold stable pointers to these records.
 */
typedef struct Observation {
    long observation_id;
    char satellite_name[100];
    double start_time;        /* Unix epoch seconds */
    double end_time;          /* Unix epoch seconds */
    double frequency;         /* Center frequency in Hz */
    double signal_strength;   /* Calibrated peak signal strength (dB) */
    double signal_mean;       /* Calibrated mean signal strength (dB) */
    double latitude;
    double longitude;
    double altitude;
    char start_time_iso[40];
    char file_path[512];
} Observation;

/**
 * Dynamic array of Observation pointers returned by index lookups and queries.
 */
typedef struct ObsResultSet {
    Observation **items;
    int count;
    int capacity;
} ObsResultSet;

ObsResultSet *obs_set_create(int initial_cap);
void obs_set_free(ObsResultSet *set);
int obs_set_add(ObsResultSet *set, Observation *obs);
void obs_set_deduplicate(ObsResultSet *set);

ObsResultSet *obs_set_clone(const ObsResultSet *src);
ObsResultSet *obs_set_intersect(const ObsResultSet *a, const ObsResultSet *b);
ObsResultSet *obs_set_union(const ObsResultSet *a, const ObsResultSet *b);
ObsResultSet *obs_set_difference(const ObsResultSet *universe, const ObsResultSet *exclude);

void obs_print_row(const Observation *obs);
void obs_set_print(const ObsResultSet *set, int limit);

#endif /* SATNOGS_OBSERVATION_H */
