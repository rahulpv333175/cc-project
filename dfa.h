#ifndef DFA_H
#define DFA_H

#include "nfa.h"

#define MAX_DFA_STATES 512
#define ALPHABET_SIZE  26

/*
 * Performs subset construction: NFA -> DFA.
 * start: NFA start state
 * final: NFA final/accept state
 */
void nfa_to_dfa(State *start, State *final);

/* Write DFA to Graphviz dot file */
void write_dfa_dot(const char *filename);

/*
 * Simulate a string on the DFA.
 * Returns 1 if accepted, 0 if rejected.
 * Prints result to stdout.
 */
int dfa_simulate(const char *input);

/*
 * Minimize the DFA using the table-filling (Myhill-Nerode) algorithm.
 * Must be called after nfa_to_dfa().
 * Prints the minimized DFA table.
 */
void minimize_dfa(void);

/* Write minimized DFA to dot file */
void write_min_dfa_dot(const char *filename);

/* Reset DFA state for next regex */
void reset_dfa(void);

#endif
