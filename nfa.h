#ifndef NFA_H
#define NFA_H

#define MAX_STATES 512

typedef struct State {
    int id;
    char symbol;             // transition symbol or 'E' for epsilon
    struct State *out1;      // first outgoing edge
    struct State *out2;      // second outgoing edge (used for union/star)
} State;

typedef struct Fragment {
    State *start;
    State *end;
} Fragment;

/* Global NFA state array (used by DFA subset construction) */
extern State *all_states[MAX_STATES];
extern int state_count;

/* Function declarations */
Fragment regex_to_nfa(char *postfix);
void print_nfa(void);
void write_nfa_dot(const char *filename, Fragment nfa);
void free_nfa(void);
void reset_nfa(void);

#endif
