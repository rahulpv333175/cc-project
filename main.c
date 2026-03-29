/*
 * Regex → NFA → DFA  (Compiler Construction Project)
 *
 * Pipeline:
 *   1. Read regex from user (supports a-z, |, *, +, ?, (), implicit concat)
 *   2. Insert explicit '.' for concatenation
 *   3. Validate input
 *   4. Convert infix → postfix (Shunting-Yard)
 *   5. Thompson's Construction → ε-NFA
 *   6. Subset Construction → DFA
 *   7. DFA Minimization (table-filling)
 *   8. String simulation (accept / reject)
 *   9. Graphviz dot output
 *
 * Build:  gcc -Wall -o regex main.c nfa.c dfa.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "nfa.h"
#include "dfa.h"

#define MAX 512

/* ── Input validation ────────────────────────────────────────────────── */
/*
 * Returns 1 and sets errmsg if the regex has a structural error.
 * Checks:
 *   - Only allowed characters
 *   - Balanced parentheses
 *   - Operator not at start/end
 *   - No consecutive binary operators
 */
int validate_regex(const char *re, char *errmsg, size_t esz) {
    int depth = 0;
    int len = (int)strlen(re);

    if (len == 0) { snprintf(errmsg, esz, "Empty regex"); return 1; }

    for (int i = 0; i < len; i++) {
        char c = re[i];

        /* Allowed chars */
        if (!((c >= 'a' && c <= 'z') ||
               c == '|' || c == '*' || c == '+' || c == '?' ||
               c == '(' || c == ')')) {
            snprintf(errmsg, esz, "Invalid character '%c' at position %d", c, i+1);
            return 1;
        }

        if (c == '(') depth++;
        if (c == ')') {
            depth--;
            if (depth < 0) {
                snprintf(errmsg, esz, "Unmatched ')' at position %d", i+1);
                return 1;
            }
        }

        /* Binary operator (| ) cannot be first or last */
        if (c == '|') {
            if (i == 0 || i == len-1) {
                snprintf(errmsg, esz, "'|' cannot be first or last character");
                return 1;
            }
            char prev = re[i-1], next = re[i+1];
            if (prev == '(' || prev == '|') {
                snprintf(errmsg, esz, "'|' after '%c' at position %d is invalid", prev, i+1);
                return 1;
            }
            if (next == ')' || next == '|') {
                snprintf(errmsg, esz, "'|' before '%c' at position %d is invalid", next, i+1);
                return 1;
            }
        }

        /* Postfix operators cannot be first or right after another operator */
        if (c == '*' || c == '+' || c == '?') {
            if (i == 0) {
                snprintf(errmsg, esz, "'%c' cannot be the first character", c);
                return 1;
            }
            char prev = re[i-1];
            if (prev == '|' || prev == '(') {
                snprintf(errmsg, esz, "'%c' after '%c' at position %d is invalid", c, prev, i+1);
                return 1;
            }
        }
    }

    if (depth != 0) {
        snprintf(errmsg, esz, "%d unmatched '(' in expression", depth);
        return 1;
    }
    return 0;
}

/* ── Explicit concatenation insertion ────────────────────────────────── */
/*
 * Inserts '.' where implicit concatenation occurs:
 *   letter / ) / star / plus / ? followed by letter / (
 *   same rule applies symmetrically
 */
void add_explicit_concatenation(const char *infix, char *output) {
    int k = 0;
    for (int i = 0; infix[i] != '\0'; i++) {
        char c    = infix[i];
        char next = infix[i+1];
        output[k++] = c;
        if (next == '\0') break;

        int left_ok  = (c == ')' || c == '*' || c == '+' || c == '?' ||
                        (c >= 'a' && c <= 'z'));
        int right_ok = (next == '(' || (next >= 'a' && next <= 'z'));

        if (left_ok && right_ok)
            output[k++] = '.';
    }
    output[k] = '\0';
}

/* ── Shunting-Yard: infix → postfix ──────────────────────────────────── */
static int precedence(char c) {
    if (c == '*' || c == '+' || c == '?') return 3;
    if (c == '.')  return 2;
    if (c == '|')  return 1;
    return 0;
}

static int is_left_assoc(char c) {
    return (c == '.' || c == '|');  /* unary postfix ops handled separately */
}

void infix_to_postfix(const char *infix, char *postfix) {
    char stack[MAX];
    int top = -1, k = 0;

    for (int i = 0; infix[i] != '\0'; i++) {
        char c = infix[i];

        if ((c >= 'a' && c <= 'z')) {
            postfix[k++] = c;
        }
        else if (c == '(') {
            stack[++top] = c;
        }
        else if (c == ')') {
            while (top >= 0 && stack[top] != '(')
                postfix[k++] = stack[top--];
            if (top >= 0) top--;  /* pop '(' */
        }
        else {
            /* operator */
            while (top >= 0 && stack[top] != '(' &&
                   (precedence(stack[top]) > precedence(c) ||
                    (precedence(stack[top]) == precedence(c) && is_left_assoc(c))))
                postfix[k++] = stack[top--];
            stack[++top] = c;
        }
    }
    while (top >= 0)
        postfix[k++] = stack[top--];
    postfix[k] = '\0';
}

/* ── Safe line reader (replaces scanf) ───────────────────────────────── */
static int read_line(const char *prompt, char *buf, int bufsz) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, bufsz, stdin)) return 0;
    buf[strcspn(buf, "\r\n")] = '\0';  /* strip newline */
    return 1;
}

/* ── Main loop ───────────────────────────────────────────────────────── */
int main(void) {
    char regex[MAX], with_concat[MAX*2], postfix[MAX*2];
    char errmsg[256];

    printf("=== Regular Expression → NFA → DFA ===\n");
    printf("Supports: a-z, |, *, +, ?, ()\n");
    printf("Type 'quit' to exit.\n\n");

    while (1) {
        /* ── Step 1: Read regex ───────────────────────────────────────── */
        if (!read_line("Enter regex: ", regex, sizeof(regex))) break;
        if (strcmp(regex, "quit") == 0 || strcmp(regex, "exit") == 0) break;
        if (regex[0] == '\0') continue;

        /* ── Step 2: Validate ─────────────────────────────────────────── */
        if (validate_regex(regex, errmsg, sizeof(errmsg))) {
            printf("  Error: %s\n\n", errmsg);
            continue;
        }

        /* ── Step 3: Insert explicit '.' ─────────────────────────────── */
        add_explicit_concatenation(regex, with_concat);

        /* ── Step 4: Infix → Postfix ──────────────────────────────────── */
        infix_to_postfix(with_concat, postfix);
        printf("  With concat : %s\n", with_concat);
        printf("  Postfix     : %s\n", postfix);

        /* ── Step 5: Thompson's NFA ───────────────────────────────────── */
        reset_nfa();
        Fragment nfa = regex_to_nfa(postfix);
        print_nfa();
        write_nfa_dot("nfa.dot", nfa);

        /* ── Step 6: Subset Construction → DFA ──────────────────────── */
        nfa_to_dfa(nfa.start, nfa.end);
        write_dfa_dot("dfa.dot");

        /* ── Step 7: Minimize DFA ────────────────────────────────────── */
        minimize_dfa();
        write_min_dfa_dot("min_dfa.dot");

        /* ── Step 8: String simulation loop ─────────────────────────── */
        char input[MAX];
        printf("\nTest strings against this regex (blank line to enter new regex):\n");
        while (1) {
            if (!read_line("  Test string: ", input, sizeof(input))) goto done;
            if (input[0] == '\0') break;
            if (strcmp(input, "quit") == 0 || strcmp(input, "exit") == 0) goto done;
            dfa_simulate(input);
        }

        /* Free NFA states for next round */
        free_nfa();
        printf("\n");
    }

done:
    free_nfa();
    printf("Goodbye!\n");
    return 0;
}
