#ifndef PARSER_H
#define PARSER_H

#include "Lexer.h"

enum AstNodeType {
    AST_SELECT,
    AST_INSERT,
    AST_CREATE_TABLE,
    AST_DELETE,
    AST_UPDATE,
    AST_TRANSACTION,
    AST_WHERE,
    AST_COLUMN_REF,
    AST_LITERAL_INT,
    AST_LITERAL_STR,
    AST_BINOP,
    AST_COLUMN_DEF,
    AST_ORDER_BY
};

enum BinOpType {
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_LESS_THAN,
    OP_GREATER_THAN,
    OP_LESS_EQUAL,
    OP_GREATER_EQUAL,
    OP_AND,
    OP_OR
};

enum ColumnDataType {
    COL_TYPE_INTEGER,
    COL_TYPE_TEXT
};

class AstNode {
public:
    AstNodeType type;
    string strVal;
    long long intVal;
    BinOpType op;
    ColumnDataType colType;
    bool ascending;
    bool isPrimaryKey;

    AstNode *left;
    AstNode *right;
    vector<AstNode*> children;

    AstNode(AstNodeType t) {
        type = t;
        intVal = 0;
        ascending = false;
        isPrimaryKey = false;
        left = nullptr;
        right = nullptr;
    }

    ~AstNode() {
        if (left) delete left;
        if (right) delete right;
        for (AstNode *child : children) {
            delete child;
        }
    }
};

class Parser {
private:
    vector<Token> tokens;
    int pos;

    Token peek();
    Token advance();
    bool match(TokenType expected);
    Token expect(TokenType expected, const string &errMsg);

    AstNode* parseStatement();
    AstNode* parseCreateTable();
    AstNode* parseInsert();
    AstNode* parseSelect();
    AstNode* parseDelete();
    AstNode* parseUpdate();
    AstNode* parseTransaction();
    AstNode* parseWhereClause();
    AstNode* parseExpression();
    AstNode* parseAndExpression();
    AstNode* parseCondition();
    AstNode* parsePrimary();
    AstNode* parseOrderByClause();

public:
    Parser(const vector<Token> &tks);
    AstNode* parse();
    
    static void printAst(AstNode *node, int indent);
};

#endif // PARSER_H
