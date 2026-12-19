#ifndef SATNOGS_IMPORTER_H
#define SATNOGS_IMPORTER_H

#include "../ds/queue.h"
#include "../engine/db_engine.h"

/**
 * Import observations from a TSV file exported by read_h5.py.
 * Returns number of newly inserted records, or -1 on error.
 */
int import_tsv_file(SatnogsDB *db, const char *tsv_path);

/**
 * Import a single `.h5` file or directory of `.h5` files.
 * Uses native HDF5 C Library when compiled with -DUSE_HDF5,
 * otherwise delegates metadata extraction to read_h5.py and imports TSV.
 * Returns number of newly inserted records, or -1 on error.
 */
int import_h5_path(SatnogsDB *db, const char *h5_or_dir_path);

/**
 * Process all queued file/directory paths in FIFO order and load into SatnogsDB.
 * Returns total number of newly inserted records.
 */
int import_batch_queue(SatnogsDB *db, Queue *file_queue);

#endif /* SATNOGS_IMPORTER_H */
