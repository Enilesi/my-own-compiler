#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include "lexer.h"


#define SAFEALLOC(variable,Type) if((variable=(Type*)malloc(sizeof(Type)))==NULL)err("not enough memory")

static const char *tokenNames[] = {
    [ID] = "ID",
    [END] = "END",

    [BREAK] = "BREAK",
    [CHAR] = "CHAR",
    [DOUBLE] = "DOUBLE",
    [ELSE] = "ELSE",
    [FOR] = "FOR",
    [IF] = "IF",
    [INT] = "INT",
    [RETURN] = "RETURN",
    [STRUCT] = "STRUCT",
    [VOID] = "VOID",
    [WHILE] = "WHILE",

    [CT_INT] = "CT_INT",
    [CT_REAL] = "CT_REAL",
    [CT_CHAR] = "CT_CHAR",
    [CT_STRING] = "CT_STRING",

    [COMMA] = "COMMA",
    [SEMICOLON] = "SEMICOLON",
    [LPAR] = "LPAR",
    [RPAR] = "RPAR",
    [LBRACKET] = "LBRACKET",
    [RBRACKET] = "RBRACKET",
    [LACC] = "LACC",
    [RACC] = "RACC",

    [ADD] = "ADD",
    [SUB] = "SUB",
    [MUL] = "MUL",
    [DIV] = "DIV",
    [DOT] = "DOT",

    [AND] = "AND",
    [OR] = "OR",
    [NOT] = "NOT",
    [ASSIGN] = "ASSIGN",
    [EQUAL] = "EQUAL",
    [NOTEQ] = "NOTEQ",
    [LESS] = "LESS",
    [LESSEQ] = "LESSEQ",
    [GREATER] = "GREATER",
    [GREATEREQ] = "GREATEREQ"
};

enum {
        STATE_START,
        STATE_DECIMAL_INTEGER,
        STATE_ZERO_PREFIX,
        STATE_OCTAL_INTEGER,
        STATE_HEXADECIMAL_PREFIX,
        STATE_HEXADECIMAL_INTEGER,
        STATE_STRING_LITERAL,
        STATE_CHAR_LITERAL_START,
        STATE_CHAR_LITERAL_END,
        STATE_IDENTIFIER_BODY,
        STATE_IDENTIFIER_FINAL,
        STATE_REAL_FRACTION_START,
        STATE_REAL_FRACTION_BODY,
        STATE_REAL_EXPONENT_FROM_FRACTION,
        STATE_REAL_EXPONENT_FROM_INTEGER,
        STATE_REAL_EXPONENT_SIGN,
        STATE_REAL_EXPONENT_BODY,
        STATE_AND_SECOND,
        STATE_OR_SECOND,
        STATE_SLASH_OR_COMMENT,
        STATE_LINE_COMMENT_BODY,
        STATE_NOT_OR_NOTEQ,
        STATE_ASSIGN_OR_EQUAL,
        STATE_LESS_OR_LESSEQ,
        STATE_GREATER_OR_GREATEREQ
    };

Token *tokens = NULL;
Token *lastToken = NULL;
int line = 1;

static const char *currCharPointer = NULL;

void err(const char *format, ...)
{
    va_list argumentList;
    va_start(argumentList, format);
    fprintf(stderr, "error: ");
    vfprintf(stderr, format, argumentList);
    fputc('\n', stderr);
    va_end(argumentList);
    exit(1);
}

void tkerr(const Token *token, const char *format, ...)
{
    va_list argumentList;
    va_start(argumentList, format);
    fprintf(stderr, "error in line %d: ", token->line);
    vfprintf(stderr, format, argumentList);
    fputc('\n', stderr);
    va_end(argumentList);
    exit(1);
}

char *createString(const char *startCharPointer, const char *endCharPointer)
{
    int stringLength = (int)(endCharPointer - startCharPointer);
    char *stringValue = (char *)malloc(stringLength + 1);
    if (!stringValue) {
        err("not enough memory");
    }
    memcpy(stringValue, startCharPointer, stringLength);
    stringValue[stringLength] = '\0';
    return stringValue;
}

Token *addTk(int code)
{
    Token *newToken;
    SAFEALLOC(newToken, Token);
    newToken->code = code;
    newToken->line = line;
    newToken->next = NULL;
    if (lastToken) {
        lastToken->next = newToken;
    } else {
        tokens = newToken;
    }
    lastToken = newToken;
    return newToken;
}

void initLexer(char *buffer)
{
    tokens = NULL;
    lastToken = NULL;
    line = 1;
    currCharPointer = buffer;
}

const char *tokenName(int code)
{
    if (code >= 0 && code < (int)(sizeof(tokenNames) / sizeof(tokenNames[0])) && tokenNames[code]) {
        return tokenNames[code];
    }
    return "UNKNOWN";
}

static long getEscapedCharValue(char escapedCharacter)
{
    switch (escapedCharacter) {
        case 'a': return '\a';
        case 'b': return '\b';
        case 'f': return '\f';
        case 'n': return '\n';
        case 'r': return '\r';
        case 't': return '\t';
        case 'v': return '\v';
        case '\\': return '\\';
        case '\'': return '\'';
        case '"': return '"';
        case '0': return '\0';
        default: return -1;
    }
}

static int getKeywordCode(const char *startCharPointer, const char *endCharPointer)
{
    int characterCount = (int)(endCharPointer - startCharPointer);

    if (characterCount == 5 && !memcmp(startCharPointer, "break", 5)) return BREAK;
    if (characterCount == 4 && !memcmp(startCharPointer, "char", 4)) return CHAR;
    if (characterCount == 6 && !memcmp(startCharPointer, "double", 6)) return DOUBLE;
    if (characterCount == 4 && !memcmp(startCharPointer, "else", 4)) return ELSE;
    if (characterCount == 3 && !memcmp(startCharPointer, "for", 3)) return FOR;
    if (characterCount == 2 && !memcmp(startCharPointer, "if", 2)) return IF;
    if (characterCount == 3 && !memcmp(startCharPointer, "int", 3)) return INT;
    if (characterCount == 6 && !memcmp(startCharPointer, "return", 6)) return RETURN;
    if (characterCount == 6 && !memcmp(startCharPointer, "struct", 6)) return STRUCT;
    if (characterCount == 4 && !memcmp(startCharPointer, "void", 4)) return VOID;
    if (characterCount == 5 && !memcmp(startCharPointer, "while", 5)) return WHILE;

    return ID;
}

int getNextToken(void)
{

    int currentState = STATE_START;
    const char *startCharPointer = NULL;
    Token *currentToken;
    char *textValue;
    long charValue = 0;

    while (1) {
        char currentChar = *currCharPointer;

        switch (currentState) {
            case STATE_START:
                if (currentChar >= '1' && currentChar <= '9') {
                    startCharPointer = currCharPointer;
                    currCharPointer++;
                    currentState = STATE_DECIMAL_INTEGER;
                } else if (currentChar == '0') {
                    startCharPointer = currCharPointer;
                    currCharPointer++;
                    currentState = STATE_ZERO_PREFIX;
                } else if (currentChar == '"') {
                    startCharPointer = currCharPointer + 1;
                    currCharPointer++;
                    currentState = STATE_STRING_LITERAL;
                } else if (currentChar == '\'') {
                    currCharPointer++;
                    currentState = STATE_CHAR_LITERAL_START;
                } else if (isalpha((unsigned char)currentChar) || currentChar == '_') {
                    startCharPointer = currCharPointer;
                    currCharPointer++;
                    currentState = STATE_IDENTIFIER_BODY;
                } else if (currentChar == '&') {
                    currCharPointer++;
                    currentState = STATE_AND_SECOND;
                } else if (currentChar == '|') {
                    currCharPointer++;
                    currentState = STATE_OR_SECOND;
                } else if (currentChar == '/') {
                    currCharPointer++;
                    currentState = STATE_SLASH_OR_COMMENT;
                } else if (currentChar == '!') {
                    currCharPointer++;
                    currentState = STATE_NOT_OR_NOTEQ;
                } else if (currentChar == '=') {
                    currCharPointer++;
                    currentState = STATE_ASSIGN_OR_EQUAL;
                } else if (currentChar == '<') {
                    currCharPointer++;
                    currentState = STATE_LESS_OR_LESSEQ;
                } else if (currentChar == '>') {
                    currCharPointer++;
                    currentState = STATE_GREATER_OR_GREATEREQ;
                } else if (currentChar == ',') {
                    currCharPointer++;
                    addTk(COMMA);
                    return COMMA;
                } else if (currentChar == ';') {
                    currCharPointer++;
                    addTk(SEMICOLON);
                    return SEMICOLON;
                } else if (currentChar == '(') {
                    currCharPointer++;
                    addTk(LPAR);
                    return LPAR;
                } else if (currentChar == ')') {
                    currCharPointer++;
                    addTk(RPAR);
                    return RPAR;
                } else if (currentChar == '[') {
                    currCharPointer++;
                    addTk(LBRACKET);
                    return LBRACKET;
                } else if (currentChar == ']') {
                    currCharPointer++;
                    addTk(RBRACKET);
                    return RBRACKET;
                } else if (currentChar == '{') {
                    currCharPointer++;
                    addTk(LACC);
                    return LACC;
                } else if (currentChar == '}') {
                    currCharPointer++;
                    addTk(RACC);
                    return RACC;
                } else if (currentChar == '+') {
                    currCharPointer++;
                    addTk(ADD);
                    return ADD;
                } else if (currentChar == '-') {
                    currCharPointer++;
                    addTk(SUB);
                    return SUB;
                } else if (currentChar == '*') {
                    currCharPointer++;
                    addTk(MUL);
                    return MUL;
                } else if (currentChar == '.') {
                    currCharPointer++;
                    addTk(DOT);
                    return DOT;
                } else if (currentChar == ' ' || currentChar == '\r' || currentChar == '\t') {
                    currCharPointer++;
                } else if (currentChar == '\n') {
                    currCharPointer++;
                    line++;
                } else if (currentChar == 0) {
                    addTk(END);
                    return END;
                } else {
                    tkerr(addTk(END), "invalid character: %c", currentChar);
                }
                break;

            case STATE_DECIMAL_INTEGER:
                if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                } else if (currentChar == '.') {
                    currCharPointer++;
                    currentState = STATE_REAL_FRACTION_START;
                } else if (currentChar == 'e' || currentChar == 'E') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_FROM_INTEGER;
                } else {
                    currentToken = addTk(CT_INT);
                    currentToken->i = strtol(startCharPointer, NULL, 10);
                    return CT_INT;
                }
                break;

            case STATE_ZERO_PREFIX:
                if (currentChar == 'x' || currentChar == 'X') {
                    currCharPointer++;
                    currentState = STATE_HEXADECIMAL_PREFIX;
                } else if (currentChar >= '0' && currentChar <= '7') {
                    currCharPointer++;
                    currentState = STATE_OCTAL_INTEGER;
                } else if (currentChar == 'e' || currentChar == 'E') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_FROM_INTEGER;
                } else if (currentChar == '.') {
                    currCharPointer++;
                    currentState = STATE_REAL_FRACTION_START;
                } else {
                    currentToken = addTk(CT_INT);
                    currentToken->i = 0;
                    return CT_INT;
                }
                break;

            case STATE_OCTAL_INTEGER:
                if (currentChar >= '0' && currentChar <= '7') {
                    currCharPointer++;
                } else {
                    currentToken = addTk(CT_INT);
                    currentToken->i = strtol(startCharPointer, NULL, 8);
                    return CT_INT;
                }
                break;

            case STATE_HEXADECIMAL_PREFIX:
                if (isxdigit((unsigned char)currentChar)) {
                    currCharPointer++;
                    currentState = STATE_HEXADECIMAL_INTEGER;
                } else {
                    tkerr(addTk(END), "invalid hex number");
                }
                break;

            case STATE_HEXADECIMAL_INTEGER:
                if (isxdigit((unsigned char)currentChar)) {
                    currCharPointer++;
                } else {
                    currentToken = addTk(CT_INT);
                    currentToken->i = strtol(startCharPointer, NULL, 16);
                    return CT_INT;
                }
                break;

            case STATE_STRING_LITERAL:
                if (currentChar == '"') {
                    currentToken = addTk(CT_STRING);
                    currentToken->text = createString(startCharPointer, currCharPointer);
                    currCharPointer++;
                    return CT_STRING;
                } else if (currentChar == '\\') {
                    currCharPointer++;
                    if (*currCharPointer == 0) {
                        tkerr(addTk(END), "unterminated string");
                    }
                    if (*currCharPointer == '\n') {
                        line++;
                    }
                    currCharPointer++;
                } else if (currentChar == 0) {
                    tkerr(addTk(END), "unterminated string");
                } else {
                    if (currentChar == '\n') {
                        line++;
                    }
                    currCharPointer++;
                }
                break;

            case STATE_CHAR_LITERAL_START:
                if (currentChar == '\\') {
                    currCharPointer++;
                    if (*currCharPointer == 0) {
                        tkerr(addTk(END), "invalid char constant");
                    }
                    charValue = getEscapedCharValue(*currCharPointer);
                    if (charValue < 0) {
                        tkerr(addTk(END), "invalid escape sequence in char constant");
                    }
                    currCharPointer++;
                    currentState = STATE_CHAR_LITERAL_END;
                } else if (currentChar == '\'' || currentChar == 0 || currentChar == '\n' || currentChar == '\r') {
                    tkerr(addTk(END), "empty or invalid char constant");
                } else {
                    charValue = currentChar;
                    currCharPointer++;
                    currentState = STATE_CHAR_LITERAL_END;
                }
                break;

            case STATE_CHAR_LITERAL_END:
                if (currentChar == '\'') {
                    currentToken = addTk(CT_CHAR);
                    currentToken->i = charValue;
                    currCharPointer++;
                    return CT_CHAR;
                } else {
                    tkerr(addTk(END), "missing closing quote for char constant");
                }
                break;

            case STATE_IDENTIFIER_BODY:
                if (isalnum((unsigned char)currentChar) || currentChar == '_') {
                    currCharPointer++;
                } else {
                    currentState = STATE_IDENTIFIER_FINAL;
                }
                break;

            case STATE_IDENTIFIER_FINAL: {
                int tokenCode = getKeywordCode(startCharPointer, currCharPointer);
                currentToken = addTk(tokenCode);
                if (tokenCode == ID) {
                    currentToken->text = createString(startCharPointer, currCharPointer);
                }
                return tokenCode;
            }

            case STATE_REAL_FRACTION_START:
                if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                    currentState = STATE_REAL_FRACTION_BODY;
                } else {
                    tkerr(addTk(END), "digit expected after '.'");
                }
                break;

            case STATE_REAL_FRACTION_BODY:
                if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                } else if (currentChar == 'e' || currentChar == 'E') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_FROM_FRACTION;
                } else {
                    currentToken = addTk(CT_REAL);
                    textValue = createString(startCharPointer, currCharPointer);
                    currentToken->r = strtod(textValue, NULL);
                    free(textValue);
                    return CT_REAL;
                }
                break;

            case STATE_REAL_EXPONENT_FROM_FRACTION:
                if (currentChar == '+' || currentChar == '-') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_SIGN;
                } else if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_BODY;
                } else {
                    tkerr(addTk(END), "digit expected in exponent");
                }
                break;

            case STATE_REAL_EXPONENT_FROM_INTEGER:
                if (currentChar == '+' || currentChar == '-') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_SIGN;
                } else if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_BODY;
                } else {
                    tkerr(addTk(END), "digit expected in exponent or +-");
                }
                break;

            case STATE_REAL_EXPONENT_SIGN:
                if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                    currentState = STATE_REAL_EXPONENT_BODY;
                } else {
                    tkerr(addTk(END), "digit expected after exponent sign");
                }
                break;

            case STATE_REAL_EXPONENT_BODY:
                if (currentChar >= '0' && currentChar <= '9') {
                    currCharPointer++;
                } else {
                    currentToken = addTk(CT_REAL);
                    textValue = createString(startCharPointer, currCharPointer);
                    currentToken->r = strtod(textValue, NULL);
                    free(textValue);
                    return CT_REAL;
                }
                break;

            case STATE_AND_SECOND:
                if (currentChar == '&') {
                    currCharPointer++;
                    addTk(AND);
                    return AND;
                } else {
                    tkerr(addTk(END), "invalid character after '&' (expected '&&')");
                }
                break;

            case STATE_OR_SECOND:
                if (currentChar == '|') {
                    currCharPointer++;
                    addTk(OR);
                    return OR;
                } else {
                    tkerr(addTk(END), "invalid character after '|' (expected '||')");
                }
                break;

            case STATE_SLASH_OR_COMMENT:
                if (currentChar == '/') {
                    currCharPointer++;
                    currentState = STATE_LINE_COMMENT_BODY;
                } else {
                    addTk(DIV);
                    return DIV;
                }
                break;

            case STATE_LINE_COMMENT_BODY:
                if (currentChar == '\n') {
                    line++;
                    currCharPointer++;
                    currentState = STATE_START;
                } else if (currentChar == '\r' || currentChar == 0) {
                    currentState = STATE_START;
                } else {
                    currCharPointer++;
                }
                break;

            case STATE_NOT_OR_NOTEQ:
                if (currentChar == '=') {
                    currCharPointer++;
                    addTk(NOTEQ);
                    return NOTEQ;
                } else {
                    addTk(NOT);
                    return NOT;
                }

            case STATE_ASSIGN_OR_EQUAL:
                if (currentChar == '=') {
                    currCharPointer++;
                    addTk(EQUAL);
                    return EQUAL;
                } else {
                    addTk(ASSIGN);
                    return ASSIGN;
                }

            case STATE_LESS_OR_LESSEQ:
                if (currentChar == '=') {
                    currCharPointer++;
                    addTk(LESSEQ);
                    return LESSEQ;
                } else {
                    addTk(LESS);
                    return LESS;
                }

            case STATE_GREATER_OR_GREATEREQ:
                if (currentChar == '=') {
                    currCharPointer++;
                    addTk(GREATEREQ);
                    return GREATEREQ;
                } else {
                    addTk(GREATER);
                    return GREATER;
                }

            default:
                err("undefined state %d", currentState);
        }
    }
}

char *loadFile(const char *fileName)
{
    FILE *inputFile = fopen(fileName, "rb");
    long fileSize;
    char *fileBuffer;

    if (!inputFile) {
        err("cannot open file %s", fileName);
    }

    if (fseek(inputFile, 0, SEEK_END) != 0) {
        err("cannot seek file");
    }

    fileSize = ftell(inputFile);
    if (fileSize < 0) {
        err("cannot tell file size");
    }

    if (fseek(inputFile, 0, SEEK_SET) != 0) {
        err("cannot seek file");
    }

    fileBuffer = (char *)malloc(fileSize + 1);
    if (!fileBuffer) {
        err("not enough memory");
    }

    if (fread(fileBuffer, 1, fileSize, inputFile) != (size_t)fileSize) {
        free(fileBuffer);
        fclose(inputFile);
        err("cannot read file");
    }

    fileBuffer[fileSize] = '\0';
    fclose(inputFile);
    return fileBuffer;
}

void showTokens(void)
{
    const Token *currToken = tokens;
    while (currToken) {
        printf("%s", tokenName(currToken->code));
        if (currToken->code == ID || currToken->code == CT_STRING) {
            printf(":%s", currToken->text);
        } else if (currToken->code == CT_INT || currToken->code == CT_CHAR) {
            printf(":%ld", currToken->i);
        } else if (currToken->code == CT_REAL) {
            printf(":%g", currToken->r);
        }
        printf(" [line %d]\n", currToken->line);
        currToken = currToken->next;
    }
}

void done(void)
{
    Token *currToken = tokens;
    while (currToken) {
        Token *nextToken = currToken->next;
        if (currToken->code == ID || currToken->code == CT_STRING) {
            free(currToken->text);
        }
        free(currToken);
        currToken = nextToken;
    }
    tokens = NULL;
    lastToken = NULL;
}