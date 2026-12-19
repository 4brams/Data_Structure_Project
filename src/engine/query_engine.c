#include "query_engine.h"
#include "../ds/stack.h"

#include <ctype.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum TokenType {
    TOK_PRED,
    TOK_AND,
    TOK_OR,
    TOK_NOT,
    TOK_LPAREN,
    TOK_RPAREN
} TokenType;

typedef struct Token {
    TokenType type;
    char text[256];
} Token;

static int str_iequals(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

/* Portable civil-date to Unix epoch seconds (UTC). */
static long long days_from_civil(int y, unsigned m, unsigned d) {
    y -= (m <= 2);
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? (unsigned)-3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
}

static int parse_timestamp_value(const char *s, double *out_val) {
    if (!s || !*s) return -1;
    int y = 0;
    unsigned m = 0, d = 0, hh = 0, mm = 0;
    double ss = 0.0;

    if (strchr(s, '-') != NULL) {
        int matched = sscanf(s, "%d-%u-%uT%u:%u:%lf", &y, &m, &d, &hh, &mm, &ss);
        if (matched < 3) {
            matched = sscanf(s, "%d-%u-%u", &y, &m, &d);
            if (matched != 3) return -1;
            hh = 0; mm = 0; ss = 0.0;
        }
        if (m < 1 || m > 12 || d < 1 || d > 31) return -1;
        long long days = days_from_civil(y, m, d);
        *out_val = (double)days * 86400.0 + (double)hh * 3600.0 + (double)mm * 60.0 + ss;
        return 0;
    }

    char *endptr = NULL;
    double val = strtod(s, &endptr);
    if (endptr == s || *endptr != '\0') return -1;
    *out_val = val;
    return 0;
}

static int parse_freq_value(const char *s, double *out_val) {
    if (!s || !*s) return -1;
    char *endptr = NULL;
    double val = strtod(s, &endptr);
    if (endptr == s) return -1;

    if (*endptr == '\0') {
        *out_val = val;
        return 0;
    }
    if (str_iequals(endptr, "k") || str_iequals(endptr, "khz")) {
        *out_val = val * 1e3;
        return 0;
    }
    if (str_iequals(endptr, "m") || str_iequals(endptr, "mhz")) {
        *out_val = val * 1e6;
        return 0;
    }
    if (str_iequals(endptr, "g") || str_iequals(endptr, "ghz")) {
        *out_val = val * 1e9;
        return 0;
    }
    if (str_iequals(endptr, "hz")) {
        *out_val = val;
        return 0;
    }
    return -1;
}

static int is_relop_str(const char *s) {
    return strcmp(s, "=") == 0 || strcmp(s, "==") == 0 ||
           strcmp(s, ">=") == 0 || strcmp(s, "<=") == 0 ||
           strcmp(s, ">") == 0 || strcmp(s, "<") == 0;
}

static int tokenize_query(const char *input, Token *tokens, int max_tokens, char *err, size_t err_cap) {
    char raw_words[128][256];
    int raw_count = 0;

    const char *p = input;
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;

        if (raw_count >= 128) {
            snprintf(err, err_cap, "Query has too many tokens (max 128).");
            return -1;
        }

        if (*p == '(' || *p == ')') {
            raw_words[raw_count][0] = *p;
            raw_words[raw_count][1] = '\0';
            raw_count++;
            p++;
        } else if ((p[0] == '&' && p[1] == '&') || (p[0] == '|' && p[1] == '|')) {
            raw_words[raw_count][0] = p[0];
            raw_words[raw_count][1] = p[1];
            raw_words[raw_count][2] = '\0';
            raw_count++;
            p += 2;
        } else if (*p == '!' && p[1] != '=') {
            strcpy(raw_words[raw_count], "!");
            raw_count++;
            p++;
        } else {
            int len = 0;
            while (*p && !isspace((unsigned char)*p) && *p != '(' && *p != ')') {
                if ((p[0] == '&' && p[1] == '&') || (p[0] == '|' && p[1] == '|')) break;
                if (len < 254) {
                    raw_words[raw_count][len++] = *p;
                }
                p++;
            }
            raw_words[raw_count][len] = '\0';
            raw_count++;
        }
    }

    int count = 0;
    for (int i = 0; i < raw_count; ++i) {
        if (count >= max_tokens) {
            snprintf(err, err_cap, "Query exceeds token limit.");
            return -1;
        }
        const char *w = raw_words[i];
        Token *t = &tokens[count];
        memset(t, 0, sizeof(*t));

        if (strcmp(w, "(") == 0) {
            t->type = TOK_LPAREN;
            strcpy(t->text, "(");
        } else if (strcmp(w, ")") == 0) {
            t->type = TOK_RPAREN;
            strcpy(t->text, ")");
        } else if (str_iequals(w, "AND") || strcmp(w, "&&") == 0) {
            t->type = TOK_AND;
            strcpy(t->text, "AND");
        } else if (str_iequals(w, "OR") || strcmp(w, "||") == 0) {
            t->type = TOK_OR;
            strcpy(t->text, "OR");
        } else if (str_iequals(w, "NOT") || strcmp(w, "!") == 0) {
            t->type = TOK_NOT;
            strcpy(t->text, "NOT");
        } else {
            /* Merge spaced predicate like "sat = PEARL-1B" or "time >= 1000" */
            t->type = TOK_PRED;
            if (i + 2 < raw_count && is_relop_str(raw_words[i + 1])) {
                snprintf(t->text, sizeof(t->text), "%s%s%s",
                         raw_words[i], raw_words[i + 1], raw_words[i + 2]);
                i += 2;
            } else {
                snprintf(t->text, sizeof(t->text), "%s", w);
            }
        }
        count++;
    }
    return count;
}

static int op_precedence(TokenType t) {
    switch (t) {
        case TOK_NOT: return 3;
        case TOK_AND: return 2;
        case TOK_OR:  return 1;
        default:      return 0;
    }
}

static int is_operator(TokenType t) {
    return t == TOK_AND || t == TOK_OR || t == TOK_NOT;
}

static int shunting_yard(
    Token *infix,
    int infix_count,
    Token *postfix,
    int *postfix_count,
    char *err,
    size_t err_cap
) {
    Stack *op_stack = stack_create(32);
    if (!op_stack) {
        snprintf(err, err_cap, "Out of memory creating operator stack.");
        return -1;
    }

    int out_n = 0;
    for (int i = 0; i < infix_count; ++i) {
        Token *tok = &infix[i];
        if (tok->type == TOK_PRED) {
            postfix[out_n++] = *tok;
        } else if (tok->type == TOK_LPAREN) {
            stack_push(op_stack, tok);
        } else if (tok->type == TOK_RPAREN) {
            int found_lparen = 0;
            while (!stack_is_empty(op_stack)) {
                Token *top = (Token *)stack_pop(op_stack);
                if (top->type == TOK_LPAREN) {
                    found_lparen = 1;
                    break;
                }
                postfix[out_n++] = *top;
            }
            if (!found_lparen) {
                snprintf(err, err_cap, "Mismatched closing parenthesis ')'.");
                stack_free(op_stack);
                return -1;
            }
        } else if (is_operator(tok->type)) {
            int prec = op_precedence(tok->type);
            while (!stack_is_empty(op_stack)) {
                Token *top = (Token *)stack_peek(op_stack);
                if (!is_operator(top->type)) break;
                int top_prec = op_precedence(top->type);
                /* NOT is right-associative; AND/OR are left-associative */
                if ((tok->type != TOK_NOT && top_prec >= prec) ||
                    (tok->type == TOK_NOT && top_prec > prec)) {
                    postfix[out_n++] = *(Token *)stack_pop(op_stack);
                } else {
                    break;
                }
            }
            stack_push(op_stack, tok);
        }
    }

    while (!stack_is_empty(op_stack)) {
        Token *top = (Token *)stack_pop(op_stack);
        if (top->type == TOK_LPAREN || top->type == TOK_RPAREN) {
            snprintf(err, err_cap, "Mismatched opening parenthesis '('.");
            stack_free(op_stack);
            return -1;
        }
        postfix[out_n++] = *top;
    }

    stack_free(op_stack);
    *postfix_count = out_n;
    return 0;
}

int query_to_postfix(const char *query_str, char *out_buf, size_t out_cap, char *err_buf, size_t err_cap) {
    if (!query_str || !out_buf || out_cap == 0) return -1;
    Token infix[128], postfix[128];
    char local_err[256] = {0};
    int n_in = tokenize_query(query_str, infix, 128, local_err, sizeof(local_err));
    if (n_in < 0) {
        if (err_buf) snprintf(err_buf, err_cap, "%s", local_err);
        return -1;
    }

    int n_post = 0;
    if (shunting_yard(infix, n_in, postfix, &n_post, local_err, sizeof(local_err)) != 0) {
        if (err_buf) snprintf(err_buf, err_cap, "%s", local_err);
        return -1;
    }

    out_buf[0] = '\0';
    size_t used = 0;
    for (int i = 0; i < n_post; ++i) {
        int written = snprintf(out_buf + used, out_cap - used, "%s%s",
                               i == 0 ? "" : " ", postfix[i].text);
        if (written < 0 || (size_t)written >= out_cap - used) break;
        used += (size_t)written;
    }
    return 0;
}

static int split_predicate(const char *pred, char *field, size_t fcap, char *op, size_t ocap, char *val, size_t vcap) {
    const char *ops[] = {">=", "<=", "==", "=", ">", "<"};
    const char *hit = NULL;
    const char *matched_op = NULL;

    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); ++i) {
        const char *p = strstr(pred, ops[i]);
        if (p) {
            hit = p;
            matched_op = ops[i];
            break;
        }
    }

    if (!hit) {
        /* Shorthand bare token -> treat as sat=<token> */
        snprintf(field, fcap, "sat");
        snprintf(op, ocap, "=");
        snprintf(val, vcap, "%s", pred);
        return 0;
    }

    size_t flen = (size_t)(hit - pred);
    if (flen == 0 || flen >= fcap) return -1;
    memcpy(field, pred, flen);
    field[flen] = '\0';
    snprintf(op, ocap, "%s", strcmp(matched_op, "==") == 0 ? "=" : matched_op);
    snprintf(val, vcap, "%s", hit + strlen(matched_op));
    if (val[0] == '\0') return -1;
    return 0;
}

static ObsResultSet *eval_predicate(const SatnogsDB *db, const char *pred, QueryPlanInfo *info, char *err, size_t err_cap) {
    char field[64], op[8], val[192];
    if (split_predicate(pred, field, sizeof(field), op, sizeof(op), val, sizeof(val)) != 0) {
        snprintf(err, err_cap, "Invalid predicate syntax: '%s'", pred);
        return NULL;
    }

    if (str_iequals(field, "sat") || str_iequals(field, "satellite")) {
        if (strcmp(op, "=") != 0) {
            snprintf(err, err_cap, "Satellite filter only supports '=': '%s'", pred);
            return NULL;
        }
        if (info) info->used_hash_index = 1;
        return db_find_by_sat(db, val);
    }

    if (str_iequals(field, "id")) {
        if (strcmp(op, "=") != 0) {
            snprintf(err, err_cap, "ID filter only supports '=': '%s'", pred);
            return NULL;
        }
        char *endptr = NULL;
        long obs_id = strtol(val, &endptr, 10);
        if (endptr == val || *endptr != '\0') {
            snprintf(err, err_cap, "Invalid observation ID: '%s'", val);
            return NULL;
        }
        if (info) info->used_hash_index = 1;
        return db_find_by_id(db, obs_id);
    }

    if (str_iequals(field, "time") || str_iequals(field, "timestamp")) {
        double ts = 0.0;
        if (parse_timestamp_value(val, &ts) != 0) {
            snprintf(err, err_cap, "Invalid timestamp value: '%s'", val);
            return NULL;
        }
        if (info) info->used_avl_index = 1;
        if (strcmp(op, "=") == 0)  return db_range_time(db, ts, 1, ts, 1);
        if (strcmp(op, ">=") == 0) return db_range_time(db, ts, 1, DBL_MAX, 1);
        if (strcmp(op, ">") == 0)  return db_range_time(db, ts, 0, DBL_MAX, 1);
        if (strcmp(op, "<=") == 0) return db_range_time(db, -DBL_MAX, 1, ts, 1);
        if (strcmp(op, "<") == 0)  return db_range_time(db, -DBL_MAX, 1, ts, 0);
    }

    if (str_iequals(field, "freq") || str_iequals(field, "frequency")) {
        double freq = 0.0;
        if (parse_freq_value(val, &freq) != 0) {
            snprintf(err, err_cap, "Invalid frequency value: '%s'", val);
            return NULL;
        }
        if (info) info->used_avl_index = 1;
        if (strcmp(op, "=") == 0)  return db_range_freq(db, freq, 1, freq, 1);
        if (strcmp(op, ">=") == 0) return db_range_freq(db, freq, 1, DBL_MAX, 1);
        if (strcmp(op, ">") == 0)  return db_range_freq(db, freq, 0, DBL_MAX, 1);
        if (strcmp(op, "<=") == 0) return db_range_freq(db, -DBL_MAX, 1, freq, 1);
        if (strcmp(op, "<") == 0)  return db_range_freq(db, -DBL_MAX, 1, freq, 0);
    }

    if (str_iequals(field, "sig") || str_iequals(field, "signal")) {
        char *endptr = NULL;
        double threshold = strtod(val, &endptr);
        if (endptr == val || *endptr != '\0') {
            snprintf(err, err_cap, "Invalid signal threshold: '%s'", val);
            return NULL;
        }
        if (info) info->used_scan_filter = 1;
        ObsResultSet *res = obs_set_create(16);
        if (!res) return NULL;
        for (int i = 0; i < db->count; ++i) {
            double s = db->records[i]->signal_strength;
            int match = 0;
            if (strcmp(op, "=") == 0)       match = (s == threshold);
            else if (strcmp(op, ">=") == 0) match = (s >= threshold);
            else if (strcmp(op, ">") == 0)  match = (s > threshold);
            else if (strcmp(op, "<=") == 0) match = (s <= threshold);
            else if (strcmp(op, "<") == 0)  match = (s < threshold);
            if (match) obs_set_add(res, db->records[i]);
        }
        return res;
    }

    snprintf(err, err_cap, "Unknown query field '%s' (supported: sat, id, time, freq, sig).", field);
    return NULL;
}

ObsResultSet *query_execute(const SatnogsDB *db, const char *query_str, QueryPlanInfo *info) {
    if (info) memset(info, 0, sizeof(*info));
    if (!db || !query_str || !*query_str) {
        if (info) snprintf(info->error_msg, sizeof(info->error_msg), "Empty query string.");
        return NULL;
    }

    Token infix[128], postfix[128];
    char local_err[256] = {0};

    int n_in = tokenize_query(query_str, infix, 128, local_err, sizeof(local_err));
    if (n_in <= 0) {
        if (info) snprintf(info->error_msg, sizeof(info->error_msg), "%s",
                           local_err[0] ? local_err : "Empty query expression.");
        return NULL;
    }

    int n_post = 0;
    if (shunting_yard(infix, n_in, postfix, &n_post, local_err, sizeof(local_err)) != 0) {
        if (info) snprintf(info->error_msg, sizeof(info->error_msg), "%s", local_err);
        return NULL;
    }

    if (info) {
        size_t used = 0;
        for (int i = 0; i < n_post; ++i) {
            int w = snprintf(info->postfix_expr + used, sizeof(info->postfix_expr) - used,
                             "%s%s", i == 0 ? "" : " ", postfix[i].text);
            if (w < 0 || (size_t)w >= sizeof(info->postfix_expr) - used) break;
            used += (size_t)w;
        }
    }

    Stack *eval_stack = stack_create(32);
    if (!eval_stack) return NULL;

    for (int i = 0; i < n_post; ++i) {
        Token *tok = &postfix[i];
        if (tok->type == TOK_PRED) {
            ObsResultSet *res = eval_predicate(db, tok->text, info, local_err, sizeof(local_err));
            if (!res) goto error_cleanup;
            stack_push(eval_stack, res);
        } else if (tok->type == TOK_NOT) {
            ObsResultSet *operand = (ObsResultSet *)stack_pop(eval_stack);
            if (!operand) {
                snprintf(local_err, sizeof(local_err), "Missing operand for NOT.");
                goto error_cleanup;
            }
            ObsResultSet *universe = db_all_records(db);
            ObsResultSet *diff = obs_set_difference(universe, operand);
            obs_set_free(universe);
            obs_set_free(operand);
            if (!diff) goto error_cleanup;
            stack_push(eval_stack, diff);
        } else if (tok->type == TOK_AND || tok->type == TOK_OR) {
            ObsResultSet *right = (ObsResultSet *)stack_pop(eval_stack);
            ObsResultSet *left = (ObsResultSet *)stack_pop(eval_stack);
            if (!left || !right) {
                obs_set_free(left);
                obs_set_free(right);
                snprintf(local_err, sizeof(local_err), "Missing operand for %s.", tok->text);
                goto error_cleanup;
            }
            ObsResultSet *combined = (tok->type == TOK_AND)
                ? obs_set_intersect(left, right)
                : obs_set_union(left, right);
            obs_set_free(left);
            obs_set_free(right);
            if (!combined) goto error_cleanup;
            stack_push(eval_stack, combined);
        }
    }

    if (stack_size(eval_stack) != 1) {
        snprintf(local_err, sizeof(local_err), "Invalid query structure (missing AND/OR operator).");
        goto error_cleanup;
    }

    ObsResultSet *final_res = (ObsResultSet *)stack_pop(eval_stack);
    obs_set_deduplicate(final_res);
    stack_free(eval_stack);
    return final_res;

error_cleanup:
    while (!stack_is_empty(eval_stack)) {
        obs_set_free((ObsResultSet *)stack_pop(eval_stack));
    }
    stack_free(eval_stack);
    if (info && local_err[0]) {
        snprintf(info->error_msg, sizeof(info->error_msg), "%s", local_err);
    }
    return NULL;
}
