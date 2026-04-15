#ifndef LEXER_H
#define LEXER_H

typedef struct _Token Token;



enum {
    ID, END,
    BREAK, CHAR, DOUBLE, ELSE, FOR, IF, INT, RETURN, STRUCT, VOID, WHILE,
    CT_INT, CT_REAL, CT_CHAR, CT_STRING,
    COMMA, SEMICOLON, LPAR, RPAR, LBRACKET, RBRACKET, LACC, RACC,
    ADD, SUB, MUL, DIV, DOT,
    AND, OR, NOT, ASSIGN, EQUAL, NOTEQ, LESS, LESSEQ, GREATER, GREATEREQ
};

struct _Token {
    int code;
    union {
        char *text;
        long int i;
        double r;
    };
    int line;
    Token *next;
};

extern Token *tokens;
extern Token *lastToken;
extern int line;

void err(const char *fmt, ...);
void tkerr(const Token *tk, const char *fmt, ...);

Token *addTk(int code);
char *createString(const char *pStartCh, const char *pEndCh);

void initLexer(char *buffer);
int getNextToken(void);

void showTokens(void);
void done(void);

char *loadFile(const char *fileName);
const char *tokenName(int code);

#endif