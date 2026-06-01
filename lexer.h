#ifndef LEXER_H
#define LEXER_H

#include "Util.h"

enum TokenType {
    TOKEN_NONE = 0,
    TOKEN_SELECT,
    TOKEN_INSERT,
    TOKEN_INTO,
    TOKEN_VALUES,
    TOKEN_CREATE,
    TOKEN_TABLE,
    TOKEN_FROM,
    TOKEN_WHERE,
    TOKEN_AND,
    TOKEN_OR,
    TOKEN_ORDER,
    TOKEN_BY,
    TOKEN_ASC,
    TOKEN_DESC,
    TOKEN_DELETE,
    TOKEN_UPDATE,
    TOKEN_SET,
    TOKEN_DROP,
    TOKEN_BEGIN,
    TOKEN_COMMIT,
    TOKEN_ROLLBACK,
    TOKEN_PRIMARY,
    TOKEN_KEY,
    TOKEN_INTEGER_TYPE,
    TOKEN_TEXT_TYPE,
    TOKEN_STAR,
    TOKEN_COMMA,
    TOKEN_SEMICOLON,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_EQ,
    TOKEN_NE,
    TOKEN_LT,
    TOKEN_GT,
    TOKEN_LE,
    TOKEN_GE,
    TOKEN_IDENTIFIER,
    TOKEN_INTEGER_LITERAL,
    TOKEN_STRING_LITERAL,
    TOKEN_EOF,
    TOKEN_ERROR,
    TOKEN_TYPE_COUNT
};

class Token {
public:
    TokenType type;
    string value;
    int intVal;
    
    Token() {
        type = TOKEN_NONE;
        intVal = 0;
    }
};

class AhoNode {
public:
    AhoNode *children[128];
    AhoNode *fail;
    TokenType output;

    AhoNode() {
        for (int i = 0; i < 128; i++) children[i] = nullptr;
        fail = nullptr;
        output = TOKEN_NONE;
    }
};

class Lexer {
private:
    AhoNode *root;

    void insertKeyword(const string &keyword, TokenType tokenType);
    void buildFailLinks();
    void destroyTrie(AhoNode *node);

public:
    Lexer();
    ~Lexer();

    vector<Token> tokenise(const string &input);
};

string tokenTypeName(TokenType type);

#endif // LEXER_H
