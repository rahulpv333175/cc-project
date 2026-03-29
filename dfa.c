/*
 * DFA Construction, Simulation, and Minimization
 *
 * 1. Subset Construction (NFA -> DFA)
 *    T0 = ε-closure({start})
 *    while unmarked states exist:
 *        for each symbol a:
 *            U = ε-closure(move(T, a))
 *            add transition T --a--> U
 *
 * 2. String Simulation
 *    Walk the DFA transition table; accept iff final state reached.
 *
 * 3. DFA Minimization (Table-Filling / Myhill-Nerode)
 *    - Mark pairs (p,q) where one is final and other is not.
 *    - Iteratively mark (p,q) if move(p,a) and move(q,a) already marked.
 *    - Remaining unmarked pairs are equivalent; merge them.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dfa.h"

#define BITSET_WORDS ((MAX_STATES + 63) / 64)

/* ── StateSet (bitset over NFA state IDs) ─────────────────────────────── */
typedef struct {
    unsigned long long bits[BITSET_WORDS];
    int count;
} StateSet;

/* ── Module-level DFA tables ──────────────────────────────────────────── */
static StateSet dfa_states[MAX_DFA_STATES];
static int      dfa_state_count = 0;
static int      dfa_trans[MAX_DFA_STATES][ALPHABET_SIZE];   /* -1 = dead */
static int      dfa_final[MAX_DFA_STATES];
static int      dfa_start_index = 0;

/* Minimized DFA (built by minimize_dfa) */
static int      min_group[MAX_DFA_STATES];   /* maps old DFA state -> min state group */
static int      min_trans[MAX_DFA_STATES][ALPHABET_SIZE];
static int      min_final[MAX_DFA_STATES];
static int      min_state_count = 0;
static int      min_start = 0;
static int      minimized = 0;   /* flag: has minimize_dfa been called? */

static char alphabet[ALPHABET_SIZE];
static int  alphabet_size = 0;

/* ── Bitset helpers ───────────────────────────────────────────────────── */
static void bs_clear(StateSet *ss) {
    memset(ss->bits, 0, sizeof(ss->bits));
    ss->count = 0;
}
static void bs_set(StateSet *ss, int id) {
    int w = id / 64, b = id % 64;
    if (!(ss->bits[w] & (1ULL << b))) { ss->bits[w] |= (1ULL << b); ss->count++; }
}
static int bs_has(const StateSet *ss, int id) {
    return (ss->bits[id/64] & (1ULL << (id%64))) != 0;
}
static void bs_copy(StateSet *dst, const StateSet *src) {
    memcpy(dst->bits, src->bits, sizeof(dst->bits));
    dst->count = src->count;
}
static int bs_eq(const StateSet *a, const StateSet *b) {
    if (a->count != b->count) return 0;
    for (int i = 0; i < BITSET_WORDS; i++)
        if (a->bits[i] != b->bits[i]) return 0;
    return 1;
}

/* ── Alphabet helpers ─────────────────────────────────────────────────── */
static int sym_idx(char a) {
    for (int i = 0; i < alphabet_size; i++)
        if (alphabet[i] == a) return i;
    return -1;
}
static void build_alphabet(void) {
    alphabet_size = 0;
    for (int i = 0; i < state_count; i++) {
        State *s = all_states[i];
        char c = s->symbol;
        if (c != 'E' && c >= 'a' && c <= 'z' && sym_idx(c) < 0)
            alphabet[alphabet_size++] = c;
    }
    /* Sort for deterministic output */
    for (int i = 0; i < alphabet_size - 1; i++)
        for (int j = i+1; j < alphabet_size; j++)
            if (alphabet[i] > alphabet[j]) {
                char tmp = alphabet[i]; alphabet[i] = alphabet[j]; alphabet[j] = tmp;
            }
}

/* ── DFA state management ─────────────────────────────────────────────── */
static int find_dfa_state(const StateSet *ss) {
    for (int i = 0; i < dfa_state_count; i++)
        if (bs_eq(&dfa_states[i], ss)) return i;
    return -1;
}
static int add_dfa_state(const StateSet *ss) {
    if (dfa_state_count >= MAX_DFA_STATES) {
        fprintf(stderr, "Error: MAX_DFA_STATES exceeded\n"); exit(1);
    }
    bs_copy(&dfa_states[dfa_state_count], ss);
    return dfa_state_count++;
}

/* ── ε-closure and move ───────────────────────────────────────────────── */
static void epsilon_closure(const StateSet *T, StateSet *result) {
    bs_copy(result, T);
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i < state_count; i++) {
            State *s = all_states[i];
            if (!bs_has(result, s->id) || s->symbol != 'E') continue;
            if (s->out1 && !bs_has(result, s->out1->id)) { bs_set(result, s->out1->id); changed = 1; }
            if (s->out2 && !bs_has(result, s->out2->id)) { bs_set(result, s->out2->id); changed = 1; }
        }
    }
}

static void nfa_move(const StateSet *T, char a, StateSet *result) {
    bs_clear(result);
    for (int i = 0; i < state_count; i++) {
        State *s = all_states[i];
        if (!bs_has(T, s->id) || s->symbol != a) continue;
        if (s->out1) bs_set(result, s->out1->id);
        if (s->out2) bs_set(result, s->out2->id);
    }
}

/* ── Format StateSet as "{0,1,3}" ─────────────────────────────────────── */
static void fmt_ss(const StateSet *ss, char *buf, size_t sz) {
    char *p = buf; size_t rem = sz;
    int n = snprintf(p, rem, "{"); p += n; rem -= n;
    int first = 1;
    for (int i = 0; i < state_count && rem > 1; i++) {
        if (!bs_has(ss, all_states[i]->id)) continue;
        if (!first) { n = snprintf(p, rem, ","); p += n; rem -= n; }
        n = snprintf(p, rem, "%d", all_states[i]->id);
        p += n; rem -= n; first = 0;
    }
    snprintf(p, rem, "}");
}

/* ── Reset for next regex ─────────────────────────────────────────────── */
void reset_dfa(void) {
    dfa_state_count = 0;
    minimized = 0;
    min_state_count = 0;
    alphabet_size = 0;
    memset(dfa_trans,  -1, sizeof(dfa_trans));
    memset(dfa_final,   0, sizeof(dfa_final));
    memset(min_trans,  -1, sizeof(min_trans));
    memset(min_final,   0, sizeof(min_final));
    memset(min_group,  -1, sizeof(min_group));
}

/* ════════════════════════════════════════════════════════════════════════
 * 1. SUBSET CONSTRUCTION
 * ════════════════════════════════════════════════════════════════════════ */
void nfa_to_dfa(State *start, State *final) {
    StateSet T0, U, moved;
    int queue[MAX_DFA_STATES];
    int head = 0, tail = 0;

    reset_dfa();
    build_alphabet();

    bs_clear(&T0);
    bs_set(&T0, start->id);
    epsilon_closure(&T0, &T0);

    dfa_start_index = add_dfa_state(&T0);
    queue[tail++] = dfa_start_index;
    if (bs_has(&T0, final->id)) dfa_final[dfa_start_index] = 1;

    while (head < tail) {
        int t_idx = queue[head++];
        StateSet *T = &dfa_states[t_idx];

        for (int a = 0; a < alphabet_size; a++) {
            nfa_move(T, alphabet[a], &moved);
            if (moved.count == 0) continue;
            epsilon_closure(&moved, &U);

            int u_idx = find_dfa_state(&U);
            if (u_idx < 0) {
                u_idx = add_dfa_state(&U);
                queue[tail++] = u_idx;
                if (bs_has(&U, final->id)) dfa_final[u_idx] = 1;
            }
            dfa_trans[t_idx][a] = u_idx;
        }
    }

    /* Print DFA transition table */
    printf("\n--- DFA Transition Table (%d states) ---\n", dfa_state_count);
    char buf[512];
    for (int i = 0; i < dfa_state_count; i++) {
        fmt_ss(&dfa_states[i], buf, sizeof(buf));
        printf("  State %2d %-30s %s", i, buf, dfa_final[i] ? "[ACCEPT] " : "         ");
        for (int j = 0; j < alphabet_size; j++) {
            int t = dfa_trans[i][j];
            if (t >= 0) printf(" --%c--> %d", alphabet[j], t);
        }
        if (i == dfa_start_index) printf("  <-- start");
        printf("\n");
    }
}

/* ════════════════════════════════════════════════════════════════════════
 * 2. STRING SIMULATION
 * ════════════════════════════════════════════════════════════════════════ */
int dfa_simulate(const char *input) {
    if (dfa_state_count == 0) {
        printf("No DFA built yet.\n");
        return 0;
    }

    /* Use minimized DFA if available, else original */
    int (*trans)[ALPHABET_SIZE] = minimized ? min_trans : dfa_trans;
    int *is_final               = minimized ? min_final : dfa_final;
    int cur                     = minimized ? min_start : dfa_start_index;
    printf("  Simulating \"%s\": ", input);

    if (input[0] == '\0') {
        /* Empty string: accepted iff start state is final */
        int result = is_final[cur];
        printf("%s\n", result ? "ACCEPTED" : "REJECTED");
        return result;
    }

    for (int i = 0; input[i] != '\0'; i++) {
        char c = input[i];
        if (c < 'a' || c > 'z') {
            printf("REJECTED (invalid character '%c')\n", c);
            return 0;
        }
        int a = sym_idx(c);
        if (a < 0 || trans[cur][a] < 0) {
            printf("REJECTED (no transition on '%c' from state %d)\n", c, cur);
            return 0;
        }
        cur = trans[cur][a];
    }

    int result = is_final[cur];
    printf("%s (ended in state %d)\n", result ? "ACCEPTED" : "REJECTED", cur);
    return result;
}

/* ════════════════════════════════════════════════════════════════════════
 * 3. DFA MINIMIZATION  (Table-Filling / Myhill-Nerode)
 *
 * Step 1: Mark all pairs (p,q) where p is final and q is not.
 * Step 2: Repeat until no change: if move(p,a) and move(q,a) are marked,
 *         mark (p,q).
 * Step 3: Build equivalence classes from unmarked pairs; merge them.
 * ════════════════════════════════════════════════════════════════════════ */
void minimize_dfa(void) {
    int n = dfa_state_count;
    if (n == 0) { printf("No DFA to minimize.\n"); return; }

    /* distinguishable[i][j] = 1 if states i,j are known-different */
    /* We only use upper triangle: i < j */
    static int dist[MAX_DFA_STATES][MAX_DFA_STATES];
    memset(dist, 0, sizeof(dist));

    /* Step 1: final vs non-final */
    for (int i = 0; i < n; i++)
        for (int j = i+1; j < n; j++)
            if (dfa_final[i] != dfa_final[j])
                dist[i][j] = 1;

    /* Step 2: propagate */
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i < n; i++) {
            for (int j = i+1; j < n; j++) {
                if (dist[i][j]) continue;
                for (int a = 0; a < alphabet_size; a++) {
                    int ti = dfa_trans[i][a];
                    int tj = dfa_trans[j][a];
                    /* Treat dead (-1) as a special sink */
                    if (ti == tj) continue;
                    /* If one goes to dead and other doesn't, or both go somewhere distinct */
                    int p = (ti < tj) ? ti : tj;
                    int q = (ti < tj) ? tj : ti;
                    /* dead state: if one is -1 and other is a live final state, distinguishable */
                    if (ti < 0 || tj < 0) {
                        int live = (ti < 0) ? tj : ti;
                        /* dead treated as non-final; if live is final, they differ */
                        if (dfa_final[live]) { dist[i][j] = 1; changed = 1; break; }
                        continue;
                    }
                    if (p != q && dist[p][q]) { dist[i][j] = 1; changed = 1; break; }
                }
            }
        }
    }

    /* Step 3: assign groups (union-find style with simple scan) */
    int group[MAX_DFA_STATES];
    for (int i = 0; i < n; i++) group[i] = i;  /* each state its own group initially */

    for (int i = 0; i < n; i++)
        for (int j = i+1; j < n; j++)
            if (!dist[i][j]) {
                /* merge j into i's group */
                int gj = group[j];
                for (int k = 0; k < n; k++)
                    if (group[k] == gj) group[k] = group[i];
            }

    /* Compact group IDs to 0..min_state_count-1 */
    int remap[MAX_DFA_STATES];
    memset(remap, -1, sizeof(remap));
    min_state_count = 0;
    for (int i = 0; i < n; i++) {
        if (remap[group[i]] < 0)
            remap[group[i]] = min_state_count++;
    }
    for (int i = 0; i < n; i++) min_group[i] = remap[group[i]];

    /* Build minimized transition table */
    memset(min_trans, -1, sizeof(min_trans));
    memset(min_final,  0, sizeof(min_final));
    for (int i = 0; i < n; i++) {
        int mi = min_group[i];
        if (dfa_final[i]) min_final[mi] = 1;
        for (int a = 0; a < alphabet_size; a++) {
            int t = dfa_trans[i][a];
            if (t >= 0) min_trans[mi][a] = min_group[t];
        }
    }
    min_start = min_group[dfa_start_index];
    minimized = 1;

    printf("\n--- Minimized DFA (%d states, was %d) ---\n", min_state_count, n);
    for (int i = 0; i < min_state_count; i++) {
        printf("  State %2d %s", i, min_final[i] ? "[ACCEPT] " : "         ");
        for (int a = 0; a < alphabet_size; a++) {
            int t = min_trans[i][a];
            if (t >= 0) printf(" --%c--> %d", alphabet[a], t);
        }
        if (i == min_start) printf("  <-- start");
        printf("\n");
    }

    if (min_state_count == n)
        printf("  (DFA was already minimal)\n");
    else
        printf("  Reduced from %d to %d states (%.0f%% reduction)\n",
               n, min_state_count, 100.0 * (n - min_state_count) / n);
}

/* ════════════════════════════════════════════════════════════════════════
 * 4. DOT FILE OUTPUT
 * ════════════════════════════════════════════════════════════════════════ */
void write_dfa_dot(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) { fprintf(stderr, "Error: Cannot open %s\n", filename); return; }

    fprintf(fp, "digraph DFA {\n");
    fprintf(fp, "    rankdir=LR;\n");
    fprintf(fp, "    node [shape=circle fontname=\"Helvetica\"];\n");

    char buf[512];
    for (int i = 0; i < dfa_state_count; i++) {
        fmt_ss(&dfa_states[i], buf, sizeof(buf));
        if (dfa_final[i])
            fprintf(fp, "    S%d [label=\"%d\\n%s\" shape=doublecircle];\n", i, i, buf);
        else
            fprintf(fp, "    S%d [label=\"%d\\n%s\"];\n", i, i, buf);
    }
    fprintf(fp, "    __start [shape=point style=invis];\n");
    fprintf(fp, "    __start -> S%d [label=\"start\"];\n", dfa_start_index);

    for (int i = 0; i < dfa_state_count; i++)
        for (int j = 0; j < alphabet_size; j++) {
            int t = dfa_trans[i][j];
            if (t >= 0)
                fprintf(fp, "    S%d -> S%d [label=\"%c\"];\n", i, t, alphabet[j]);
        }

    fprintf(fp, "}\n");
    fclose(fp);
    printf("DFA written to %s\n", filename);
}

void write_min_dfa_dot(const char *filename) {
    if (!minimized) { printf("Run minimize_dfa() first.\n"); return; }
    FILE *fp = fopen(filename, "w");
    if (!fp) { fprintf(stderr, "Error: Cannot open %s\n", filename); return; }

    fprintf(fp, "digraph MinDFA {\n");
    fprintf(fp, "    rankdir=LR;\n");
    fprintf(fp, "    node [shape=circle fontname=\"Helvetica\"];\n");

    for (int i = 0; i < min_state_count; i++) {
        if (min_final[i])
            fprintf(fp, "    S%d [label=\"%d\" shape=doublecircle];\n", i, i);
        else
            fprintf(fp, "    S%d [label=\"%d\"];\n", i, i);
    }
    fprintf(fp, "    __start [shape=point style=invis];\n");
    fprintf(fp, "    __start -> S%d [label=\"start\"];\n", min_start);

    for (int i = 0; i < min_state_count; i++)
        for (int j = 0; j < alphabet_size; j++) {
            int t = min_trans[i][j];
            if (t >= 0)
                fprintf(fp, "    S%d -> S%d [label=\"%c\"];\n", i, t, alphabet[j]);
        }

    fprintf(fp, "}\n");
    fclose(fp);
    printf("Minimized DFA written to %s\n", filename);
}
