%{
#include <stdio.h>

/* Define token values manually */
#define SYMBOL 1
#define UNION  2
#define STAR   3
#define LPAREN 4
#define RPAREN 5

int yylval;
%}

%%

[a-z]      { yylval = yytext[0]; return SYMBOL; }
"|"        { return UNION; }
"*"        { return STAR; }
"("        { return LPAREN; }
")"        { return RPAREN; }
[ \t\n]    ;   /* Ignore whitespace */
.          { printf("Invalid character: %s\n", yytext); }

%%

int yywrap() { return 1; }