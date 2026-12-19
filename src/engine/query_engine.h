#ifndef SATNOGS_QUERY_ENGINE_H
#define SATNOGS_QUERY_ENGINE_H

#include "db_engine.h"

/**
 * Optional diagnostic info produced during query parsing & execution.
 */
typedef struct QueryPlanInfo {
    char postfix_expr[512];
    int used_hash_index;
    int used_avl_index;
    int used_scan_filter;
    char error_msg[256];
} QueryPlanInfo;

/**
 * Convert an infix query string into a human-readable postfix expression
 * using the custom Stack (Shunting-yard algorithm).
 * Returns 0 on success, -1 on syntax error.
 */
int query_to_postfix(const char *query_str, char *out_buf, size_t out_cap, char *err_buf, size_t err_cap);

/**
 * Parse and execute a composite query expression against SatnogsDB.
 * Supports:
 *   - Predicates: sat=<NAME>, id=<ID>, time[>=|>|<=|<|=]<VAL>, freq[>=|>|<=|<|=]<VAL>, sig[>=|>|<=|<|=]<DB>
 *   - Operators : AND (&&), OR (||), NOT (!), parentheses ( )
 * Returns an ObsResultSet (caller must free via obs_set_free), or NULL on error.
 */
ObsResultSet *query_execute(const SatnogsDB *db, const char *query_str, QueryPlanInfo *info);

#endif /* SATNOGS_QUERY_ENGINE_H */
