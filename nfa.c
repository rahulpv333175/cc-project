/*
 * NFA Construction via Thompson's Algorithm
 *
 * Each State has:
 *   - id: unique state number
 *   - symbol: the transition symbol (or 'E' for epsilon)
 *   - out1, out2: pointers to target states (max 2 outgoing edges)
 *
 * Fragment = (start_state, end_state) representing a sub-NFA.
 *
 * Supported operators (after desugaring in main.c):
 *   .  concatenation
 *   |  union / alternation
 *   *  Kleene star
 *   +  one-or-more  (desugared: e+ -> ee*)
 *   ?  zero-or-one  (desugared: e? -> e|ε)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nfa.h"

static int state_id_counter = 0;
State *all_states[MAX_STATES];
int state_count = 0;

/* Reset global NFA state for a new regex */
void reset_nfa(void) {
    state_id_counter = 0;
    state_count = 0;
}

/* Free all allocated NFA states */
void free_nfa(void) {
    for (int i = 0; i < state_count; i++) {
        free(all_states[i]);
        all_states[i] = NULL;
    }
    state_count = 0;
    state_id_counter = 0;
}

/* Create new state; symbol labels the transition from this state */
State* new_state(char symbol) {
    if (state_count >= MAX_STATES) {
        fprintf(stderr, "Error: MAX_STATES (%d) exceeded.\n", MAX_STATES);
        exit(1);
    }
    State *s = (State*)malloc(sizeof(State));
    s->id = state_id_counter++;
    s->symbol = symbol;
    s->out1 = s->out2 = NULL;
    all_states[state_count++] = s;
    return s;
}

/* Thompson: single symbol fragment: s1 --c--> s2 */
Fragment create_symbol(char c) {
    State *s1 = new_state(c);
    State *s2 = new_state('E');
    s1->out1 = s2;
    Fragment f = {s1, s2};
    return f;
}

/* Thompson: f1 . f2 -- link f1.end to f2.start via epsilon */
Fragment concatenate(Fragment f1, Fragment f2) {
    f1.end->symbol = 'E';
    f1.end->out1 = f2.start;
    Fragment f = {f1.start, f2.end};
    return f;
}

/* Thompson: f1 | f2 -- new start/end with epsilon to/from both */
Fragment union_op(Fragment f1, Fragment f2) {
    State *start = new_state('E');
    State *end   = new_state('E');
    start->out1 = f1.start;
    start->out2 = f2.start;
    f1.end->out1 = end;
    f2.end->out1 = end;
    Fragment f = {start, end};
    return f;
}

/* Thompson: f* -- zero or more */
Fragment kleene_star(Fragment f1) {
    State *start = new_state('E');
    State *end   = new_state('E');
    start->out1 = f1.start;
    start->out2 = end;
    f1.end->out1 = f1.start;
    f1.end->out2 = end;
    Fragment f = {start, end};
    return f;
}

/* Thompson: f+ -- one or more (= f . f*) */
Fragment plus_op(Fragment f1) {
    /* Clone is complex; instead restructure: start->f1.start, f1.end loops back or exits */
    State *start = new_state('E');
    State *end   = new_state('E');
    start->out1  = f1.start;
    f1.end->out1 = f1.start;   /* loop back */
    f1.end->out2 = end;        /* or exit */
    Fragment f = {start, end};
    return f;
}

/* Thompson: f? -- zero or one (= f | epsilon) */
Fragment question_op(Fragment f1) {
    State *start = new_state('E');
    State *end   = new_state('E');
    start->out1  = f1.start;   /* take f1 */
    start->out2  = end;        /* skip f1 */
    f1.end->out1 = end;
    Fragment f = {start, end};
    return f;
}

/* Convert postfix regex to NFA; returns the complete Fragment */
Fragment regex_to_nfa(char *postfix) {
    Fragment stack[MAX_STATES];
    int top = -1;

    for (int i = 0; postfix[i] != '\0'; i++) {
        char c = postfix[i];

        if ((c >= 'a' && c <= 'z') || c == 'E') {
            /* 'E' can appear if user types epsilon literally - treat as epsilon state */
            stack[++top] = create_symbol(c);
        }
        else if (c == '.') {
            if (top < 1) { fprintf(stderr, "Error: bad postfix (concat)\n"); exit(1); }
            Fragment f2 = stack[top--];
            Fragment f1 = stack[top--];
            stack[++top] = concatenate(f1, f2);
        }
        else if (c == '|') {
            if (top < 1) { fprintf(stderr, "Error: bad postfix (union)\n"); exit(1); }
            Fragment f2 = stack[top--];
            Fragment f1 = stack[top--];
            stack[++top] = union_op(f1, f2);
        }
        else if (c == '*') {
            if (top < 0) { fprintf(stderr, "Error: bad postfix (star)\n"); exit(1); }
            Fragment f = stack[top--];
            stack[++top] = kleene_star(f);
        }
        else if (c == '+') {
            if (top < 0) { fprintf(stderr, "Error: bad postfix (plus)\n"); exit(1); }
            Fragment f = stack[top--];
            stack[++top] = plus_op(f);
        }
        else if (c == '?') {
            if (top < 0) { fprintf(stderr, "Error: bad postfix (question)\n"); exit(1); }
            Fragment f = stack[top--];
            stack[++top] = question_op(f);
        }
    }

    if (top != 0) {
        fprintf(stderr, "Error: malformed postfix expression (stack size %d at end)\n", top+1);
        exit(1);
    }
    return stack[top];
}

/* Print NFA transitions to console */
void print_nfa(void) {
    printf("\n--- NFA Transition Table (%d states) ---\n", state_count);
    for (int i = 0; i < state_count; i++) {
        State *s = all_states[i];
        char sym = (s->symbol == 'E') ? 'e' : s->symbol;
        if (s->out1)
            printf("  State %2d --%c--> State %d\n", s->id, sym, s->out1->id);
        if (s->out2)
            printf("  State %2d --%c--> State %d\n", s->id, sym, s->out2->id);
        if (!s->out1 && !s->out2)
            printf("  State %2d  [no outgoing transitions]\n", s->id);
    }
}

/*
 * Writes NFA to a Graphviz .dot file.
 * - Start: arrow from invisible node
 * - Final: double circle
 * - Epsilon: labeled "ε"
 */
void write_nfa_dot(const char *filename, Fragment nfa) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        fprintf(stderr, "Error: Cannot open %s for writing\n", filename);
        return;
    }
    fprintf(fp, "digraph NFA {\n");
    fprintf(fp, "    rankdir=LR;\n");
    fprintf(fp, "    node [shape=circle fontname=\"Helvetica\"];\n");
    fprintf(fp, "    start [shape=point style=invis];\n");
    fprintf(fp, "    %d [shape=doublecircle label=\"%d\\n(accept)\"];\n",
            nfa.end->id, nfa.end->id);
    fprintf(fp, "    start -> %d [label=\"start\"];\n", nfa.start->id);

    for (int i = 0; i < state_count; i++) {
        State *s = all_states[i];
        char lbl[8];
        if (s->symbol == 'E') snprintf(lbl, sizeof(lbl), "\xce\xb5"); /* UTF-8 ε */
        else                   snprintf(lbl, sizeof(lbl), "%c", s->symbol);

        if (s->out1)
            fprintf(fp, "    %d -> %d [label=\"%s\"];\n", s->id, s->out1->id, lbl);
        if (s->out2)
            fprintf(fp, "    %d -> %d [label=\"%s\"];\n", s->id, s->out2->id, lbl);
    }
    fprintf(fp, "}\n");
    fclose(fp);
    printf("NFA written to %s\n", filename);
}
