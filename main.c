#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"

int main(int argc, char **argv)
{
    char *buf;

    if (argc != 2) {
        fprintf(stderr, "usage: %s file.atomc\n", argv[0]);
        return 1;
    }

    buf = loadFile(argv[1]);
    initLexer(buf);

    while (getNextToken() != END) {
    }

    showTokens();

    done();
    free(buf);
    return 0;
}