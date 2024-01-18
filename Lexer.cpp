#include "Lexer.h"
#include <queue>
#include <cctype>

Lexer::Lexer() {
    root = new AhoNode();

    insertKeyword("select", TOKEN_SELECT);
    insertKeyword("insert", TOKEN_INSERT);
    insertKeyword("into", TOKEN_INTO);
    insertKeyword("values", TOKEN_VALUES);
    insertKeyword("create", TOKEN_CREATE);
    insertKeyword("table", TOKEN_TABLE);
    insertKeyword("from", TOKEN_FROM);
    insertKeyword("where", TOKEN_WHERE);
    insertKeyword("and", TOKEN_AND);
    insertKeyword("or", TOKEN_OR);
    insertKeyword("order", TOKEN_ORDER);
    insertKeyword("by", TOKEN_BY);
    insertKeyword("asc", TOKEN_ASC);
    insertKeyword("desc", TOKEN_DESC);
    insertKeyword("delete", TOKEN_DELETE);
    insertKeyword("update", TOKEN_UPDATE);
    insertKeyword("set", TOKEN_SET);
    insertKeyword("drop", TOKEN_DROP);
    insertKeyword("begin", TOKEN_BEGIN);
    insertKeyword("commit", TOKEN_COMMIT);
    insertKeyword("rollback", TOKEN_ROLLBACK);
    insertKeyword("primary", TOKEN_PRIMARY);
    insertKeyword("key", TOKEN_KEY);
    insertKeyword("integer", TOKEN_INTEGER_TYPE);
    insertKeyword("text", TOKEN_TEXT_TYPE);

    buildFailLinks();
}

Lexer::~Lexer() {
    destroyTrie(root);
}

void Lexer::destroyTrie(AhoNode *node) {
    if (!node) return;
    for (int i = 0; i < 128; i++) {
        if (node->children[i]) destroyTrie(node->children[i]);
    }
    delete node;
}

void Lexer::insertKeyword(const string &keyword, TokenType tokenType) {
    AhoNode *cur = root;
    for (char c : keyword) {
        int idx = (unsigned char)c;
        if (!cur->children[idx]) {
            cur->children[idx] = new AhoNode();
        }
        cur = cur->children[idx];
    }
    cur->output = tokenType;
}

void Lexer::buildFailLinks() {
    queue<AhoNode*> q;

    for (int i = 0; i < 128; i++) {
        if (root->children[i]) {
            root->children[i]->fail = root;
            q.push(root->children[i]);
        }
    }

    while (!q.empty()) {
        AhoNode *cur = q.front();
        q.pop();

        for (int i = 0; i < 128; i++) {
            AhoNode *child = cur->children[i];
            if (!child) continue;

            AhoNode *fail = cur->fail;
            while (fail && !fail->children[i]) {
                fail = fail->fail;
            }
            child->fail = (fail && fail->children[i] != child) ? fail->children[i] : root;

            if (child->output == TOKEN_NONE && child->fail->output != TOKEN_NONE) {
                child->output = child->fail->output;
            }

            q.push(child);
        }
    }
}

vector<Token> Lexer::tokenise(const string &input) {
    vector<Token> list;

    int i = 0;
    int len = input.length();

    while (i < len) {
        if (isspace((unsigned char)input[i])) {
            i++;
            continue;
        }

        if (input[i] == '\'') {
            i++;
            int start = i;
            while (i < len && input[i] != '\'') i++;
            Token t;
            t.type = TOKEN_STRING_LITERAL;
            t.value = input.substr(start, i - start);
            list.push_back(t);
            if (i < len) i++;
            continue;
        }

        if (isdigit((unsigned char)input[i])) {
            int start = i;
            while (i < len && isdigit((unsigned char)input[i])) i++;
            Token t;
            t.type = TOKEN_INTEGER_LITERAL;
            t.value = input.substr(start, i - start);
            t.intVal = stoi(t.value);
            list.push_back(t);
            continue;
        }

        bool matchedSymbol = true;
        Token symToken;

        switch (input[i]) {
            case '*': symToken.type = TOKEN_STAR; symToken.value = "*"; i++; break;
            case ',': symToken.type = TOKEN_COMMA; symToken.value = ","; i++; break;
            case ';': symToken.type = TOKEN_SEMICOLON; symToken.value = ";"; i++; break;
            case '(': symToken.type = TOKEN_LPAREN; symToken.value = "("; i++; break;
            case ')': symToken.type = TOKEN_RPAREN; symToken.value = ")"; i++; break;
            case '=': symToken.type = TOKEN_EQ; symToken.value = "="; i++; break;
            case '<':
                if (i + 1 < len && input[i+1] == '=') {
                    symToken.type = TOKEN_LE; symToken.value = "<="; i += 2;
                }
                else {
                    symToken.type = TOKEN_LT; symToken.value = "<"; i++;
                }
                break;
            case '>':
                if (i + 1 < len && input[i+1] == '=') {
                    symToken.type = TOKEN_GE; symToken.value = ">="; i += 2;
                }
                else {
                    symToken.type = TOKEN_GT; symToken.value = ">"; i++;
                }
                break;
            case '!':
                if (i + 1 < len && input[i+1] == '=') {
                    symToken.type = TOKEN_NE; symToken.value = "!="; i += 2;
                }
                else {
                    symToken.type = TOKEN_ERROR; symToken.value = "!"; i++;
                }
                break;
            default: matchedSymbol = false; break;
        }

        if (matchedSymbol) {
            list.push_back(symToken);
            continue;
        }

        if (isalpha((unsigned char)input[i]) || input[i] == '_') {
            int start = i;
            while (i < len && (isalnum((unsigned char)input[i]) || input[i] == '_')) {
                i++;
            }

            string word = input.substr(start, i - start);
            string lowerWord = "";
            for (char c : word) lowerWord += tolower(c);

            AhoNode *state = root;
            bool isKeyword = false;
            TokenType kwType = TOKEN_NONE;

            for (char c : lowerWord) {
                int idx = (unsigned char)c;
                while (state != root && !state->children[idx]) {
                    state = state->fail;
                }
                if (state->children[idx]) {
                    state = state->children[idx];
                }
            }

            if (state->output != TOKEN_NONE) {
                isKeyword = true;
                kwType = state->output;
            }

            Token t;
            if (isKeyword && state->output != TOKEN_NONE) {
                t.type = kwType;
            }
            else {
                t.type = TOKEN_IDENTIFIER;
            }
            t.value = word;
            list.push_back(t);
            continue;
        }

        i++;
    }

    Token eof;
    eof.type = TOKEN_EOF;
    list.push_back(eof);

    return list;
}

string tokenTypeName(TokenType type) {
    switch (type) {
        case TOKEN_NONE: return "NONE";
        case TOKEN_SELECT: return "SELECT";
        case TOKEN_INSERT: return "INSERT";
        case TOKEN_INTO: return "INTO";
        case TOKEN_VALUES: return "VALUES";
        case TOKEN_CREATE: return "CREATE";
        case TOKEN_TABLE: return "TABLE";
        case TOKEN_FROM: return "FROM";
        case TOKEN_WHERE: return "WHERE";
        case TOKEN_AND: return "AND";
        case TOKEN_OR: return "OR";
        case TOKEN_ORDER: return "ORDER";
        case TOKEN_BY: return "BY";
        case TOKEN_ASC: return "ASC";
        case TOKEN_DESC: return "DESC";
        case TOKEN_DELETE: return "DELETE";
        case TOKEN_UPDATE: return "UPDATE";
        case TOKEN_SET: return "SET";
        case TOKEN_DROP: return "DROP";
        case TOKEN_BEGIN: return "BEGIN";
        case TOKEN_COMMIT: return "COMMIT";
        case TOKEN_ROLLBACK: return "ROLLBACK";
        case TOKEN_PRIMARY: return "PRIMARY";
        case TOKEN_KEY: return "KEY";
        case TOKEN_INTEGER_TYPE: return "INTEGER_TYPE";
        case TOKEN_TEXT_TYPE: return "TEXT_TYPE";
        case TOKEN_STAR: return "*";
        case TOKEN_COMMA: return ",";
        case TOKEN_SEMICOLON: return ";";
        case TOKEN_LPAREN: return "(";
        case TOKEN_RPAREN: return ")";
        case TOKEN_EQ: return "=";
        case TOKEN_NE: return "!=";
        case TOKEN_LT: return "<";
        case TOKEN_GT: return ">";
        case TOKEN_LE: return "<=";
        case TOKEN_GE: return ">=";
        case TOKEN_IDENTIFIER: return "IDENTIFIER";
        case TOKEN_INTEGER_LITERAL: return "INTEGER";
        case TOKEN_STRING_LITERAL: return "STRING";
        case TOKEN_EOF: return "EOF";
        case TOKEN_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}
