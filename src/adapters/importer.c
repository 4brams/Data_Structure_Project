#include "importer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int ends_with_ci(const char *str, const char *suffix) {
    size_t slen = strlen(str);
    size_t tlen = strlen(suffix);
    if (slen < tlen) return 0;
    const char *p = str + (slen - tlen);
    for (size_t i = 0; i < tlen; ++i) {
        if (tolower((unsigned char)p[i]) != tolower((unsigned char)suffix[i])) return 0;
    }
    return 1;
}

static int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static int is_directory(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return (st.st_mode & S_IFDIR) != 0;
}

/* Split a TSV line in-place into at most max_cols columns. */
static int split_tsv_line(char *line, char **cols, int max_cols) {
    int count = 0;
    char *p = line;
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[--len] = '\0';
    }

    cols[count++] = p;
    while (*p && count < max_cols) {
        if (*p == '\t') {
            *p = '\0';
            cols[count++] = p + 1;
        }
        p++;
    }
    return count;
}

int import_tsv_file(SatnogsDB *db, const char *tsv_path) {
    if (!db || !tsv_path) return -1;
    FILE *fp = fopen(tsv_path, "r");
    if (!fp) {
        fprintf(stderr, "[importer] Cannot open TSV file: %s\n", tsv_path);
        return -1;
    }

    char line[2048];
    int line_no = 0;
    int inserted = 0;

    while (fgets(line, sizeof(line), fp)) {
        line_no++;
        if (line[0] == '\0' || line[0] == '\n' || line[0] == '\r') continue;

        char *cols[16] = {0};
        int ncols = split_tsv_line(line, cols, 16);
        if (line_no == 1 && strcmp(cols[0], "observation_id") == 0) {
            continue; /* Skip header row */
        }
        if (ncols < 12) {
            fprintf(stderr, "[importer] Skipping malformed line %d in %s (cols=%d)\n",
                    line_no, tsv_path, ncols);
            continue;
        }

        Observation obs;
        memset(&obs, 0, sizeof(obs));
        obs.observation_id = strtol(cols[0], NULL, 10);
        snprintf(obs.satellite_name, sizeof(obs.satellite_name), "%s", cols[1]);
        obs.start_time = strtod(cols[2], NULL);
        obs.end_time = strtod(cols[3], NULL);
        obs.frequency = strtod(cols[4], NULL);
        obs.signal_strength = strtod(cols[5], NULL);
        obs.signal_mean = strtod(cols[6], NULL);
        obs.latitude = strtod(cols[7], NULL);
        obs.longitude = strtod(cols[8], NULL);
        obs.altitude = strtod(cols[9], NULL);
        snprintf(obs.start_time_iso, sizeof(obs.start_time_iso), "%s", cols[10]);
        snprintf(obs.file_path, sizeof(obs.file_path), "%s", cols[11]);

        int rc = db_insert(db, &obs);
        if (rc == 0) inserted++;
    }

    fclose(fp);
    return inserted;
}

static const char *locate_read_h5_script(void) {
    const char *env_path = getenv("SATNOGS_READ_H5");
    if (env_path && file_exists(env_path)) return env_path;
    if (file_exists("read_h5.py")) return "read_h5.py";
    if (file_exists("../read_h5.py")) return "../read_h5.py";
    if (file_exists("Data_Structure_Project/read_h5.py")) return "Data_Structure_Project/read_h5.py";
    return NULL;
}

#ifdef USE_HDF5
/* Optional native HDF5 C Library integration hook (-DUSE_HDF5 -lhdf5) */
#include <hdf5.h>
static int native_hdf5_available(void) { return 1; }
#else
static int native_hdf5_available(void) { return 0; }
#endif

int import_h5_path(SatnogsDB *db, const char *h5_or_dir_path) {
    if (!db || !h5_or_dir_path) return -1;
    if (!file_exists(h5_or_dir_path)) {
        fprintf(stderr, "[importer] Path does not exist: %s\n", h5_or_dir_path);
        return -1;
    }

    (void)native_hdf5_available();

    const char *script = locate_read_h5_script();
    if (!script) {
        fprintf(stderr, "[importer] Could not locate read_h5.py (set SATNOGS_READ_H5 env var).\n");
        return -1;
    }

    char tmp_tsv[512];
#ifdef _WIN32
    const char *tmp_dir = getenv("TEMP");
    if (!tmp_dir) tmp_dir = ".";
    snprintf(tmp_tsv, sizeof(tmp_tsv), "%s\\satnogs_import_%ld.tsv", tmp_dir, (long)db->count);
#else
    snprintf(tmp_tsv, sizeof(tmp_tsv), "/tmp/satnogs_import_%ld.tsv", (long)db->count);
#endif

    char cmd[1536];
    const char *mode_flag = is_directory(h5_or_dir_path) ? "--dir" : "--file";
    snprintf(cmd, sizeof(cmd), "python \"%s\" %s \"%s\" --out \"%s\"",
             script, mode_flag, h5_or_dir_path, tmp_tsv);

    int rc = system(cmd);
    if (rc != 0) {
        fprintf(stderr, "[importer] read_h5.py failed (exit=%d) for: %s\n", rc, h5_or_dir_path);
        return -1;
    }

    int count = import_tsv_file(db, tmp_tsv);
    remove(tmp_tsv);
    return count;
}

int import_batch_queue(SatnogsDB *db, Queue *file_queue) {
    if (!db || !file_queue) return -1;
    int total_inserted = 0;

    while (!queue_is_empty(file_queue)) {
        char *path = queue_dequeue(file_queue);
        if (!path) break;

        int added = 0;
        if (ends_with_ci(path, ".tsv")) {
            added = import_tsv_file(db, path);
        } else if (ends_with_ci(path, ".h5") || is_directory(path)) {
            added = import_h5_path(db, path);
        } else {
            fprintf(stderr, "[importer] Unsupported file type (expected .h5, .tsv, or dir): %s\n", path);
            added = -1;
        }

        if (added >= 0) {
            total_inserted += added;
            printf("[Queue] Imported %-3d record(s) from %s\n", added, path);
        }
        free(path);
    }

    return total_inserted;
}
