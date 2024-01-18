#include "Parser.h"

Parser::Parser(const vector<Token> &tks) {
    tokens = tks;
    pos = 0;
}

Token Parser::peek() {
    if (pos >= tokens.size()) {
        Token t;
        t.type = TOKEN_EOF;
        return t;
    }
    return tokens[pos];
}

Token Parser::advance() {
    if (pos >= tokens.size()) {
        Token t;
        t.type = TOKEN_EOF;
        return t;
    }
    return tokens[pos++];
}

bool Parser::match(TokenType expected) {
    if (peek().type == expected) {
        advance();
        return true;
    }
    return false;
}

Token Parser::expect(TokenType expected, const string &errMsg) {
    Token t = peek();
    if (t.type != expected) {
        cerr<<"Parse error: "<<errMsg<<", got "<<tokenTypeName(t.type)<<" ('"<<t.value<<"')\n";
        Token errToken;
        errToken.type = TOKEN_ERROR;
        return errToken;
    }
    return advance();
}

AstNode* Parser::parse() {
    if (tokens.empty()) return nullptr;

    TokenType first = peek().type;

    switch (first) {
        case TOKEN_SELECT: return parseSelect();
        case TOKEN_INSERT: return parseInsert();
        case TOKEN_CREATE: return parseCreateTable();
        case TOKEN_DELETE: return parseDelete();
        case TOKEN_UPDATE: return parseUpdate();
        case TOKEN_BEGIN:
        case TOKEN_COMMIT:
        case TOKEN_ROLLBACK: return parseTransaction();
        default:
            cerr<<"Parse error: unexpected token "<<tokenTypeName(first)<<" at start\n";
            return nullptr;
    }
}

AstNode* Parser::parseSelect() {
    if (!match(TOKEN_SELECT)) return nullptr;

    AstNode *node = new AstNode(AST_SELECT);

    if (peek().type == TOKEN_STAR) {
        advance();
    }
    else {
        do {
            AstNode *col = new AstNode(AST_COLUMN_REF);
            Token t = expect(TOKEN_IDENTIFIER, "expected column name");
            if (t.type == TOKEN_ERROR) {
                delete col;
                delete node;
                return nullptr;
            }
            col->strVal = t.value;
            node->children.push_back(col);
        } while (match(TOKEN_COMMA));
    }

    if (expect(TOKEN_FROM, "expected FROM").type == TOKEN_ERROR) { delete node; return nullptr; }
    
    Token table = expect(TOKEN_IDENTIFIER, "expected table name");
    if (table.type == TOKEN_ERROR) { delete node; return nullptr; }
    node->strVal = table.value;

    if (peek().type == TOKEN_WHERE) {
        node->left = parseWhereClause();
        if (!node->left) { delete node; return nullptr; }
    }

    if (match(TOKEN_ORDER)) {
        if (expect(TOKEN_BY, "expected BY").type == TOKEN_ERROR) { delete node; return nullptr; }

        AstNode *order = new AstNode(AST_ORDER_BY);
        Token col = expect(TOKEN_IDENTIFIER, "expected column name for ORDER BY");
        if (col.type == TOKEN_ERROR) { delete order; delete node; return nullptr; }
        order->strVal = col.value;

        if (match(TOKEN_DESC)) {
            order->ascending = false;
        }
        else if (match(TOKEN_ASC)) {
            order->ascending = true;
        }
        else {
            order->ascending = true;
        }
        node->right = order;
    }

    match(TOKEN_SEMICOLON);

    return node;
}

AstNode* Parser::parseInsert() {
    if (!match(TOKEN_INSERT)) return nullptr;
    if (expect(TOKEN_INTO, "expected INTO").type == TOKEN_ERROR) return nullptr;

    AstNode *node = new AstNode(AST_INSERT);
    Token table = expect(TOKEN_IDENTIFIER, "expected table name");
    if (table.type == TOKEN_ERROR) { delete node; return nullptr; }
    node->strVal = table.value;

    if (expect(TOKEN_VALUES, "expected VALUES").type == TOKEN_ERROR) { delete node; return nullptr; }
    if (expect(TOKEN_LPAREN, "expected '('").type == TOKEN_ERROR) { delete node; return nullptr; }

    do {
        Token t = peek();
        if (t.type == TOKEN_INTEGER_LITERAL) {
            advance();
            AstNode *val = new AstNode(AST_LITERAL_INT);
            val->intVal = t.intVal;
            node->children.push_back(val);
        }
        else if (t.type == TOKEN_STRING_LITERAL) {
            advance();
            AstNode *val = new AstNode(AST_LITERAL_STR);
            val->strVal = t.value;
            node->children.push_back(val);
        }
        else {
            cerr<<"Parse error: expected value, got "<<tokenTypeName(t.type)<<"\n";
            delete node;
            return nullptr;
        }
    } while (match(TOKEN_COMMA));

    if (expect(TOKEN_RPAREN, "expected ')'").type == TOKEN_ERROR) { delete node; return nullptr; }

    match(TOKEN_SEMICOLON);
    return node;
}

AstNode* Parser::parseCreateTable() {
    if (!match(TOKEN_CREATE)) return nullptr;
    if (expect(TOKEN_TABLE, "expected TABLE").type == TOKEN_ERROR) return nullptr;

    AstNode *node = new AstNode(AST_CREATE_TABLE);
    Token table = expect(TOKEN_IDENTIFIER, "expected table name");
    if (table.type == TOKEN_ERROR) { delete node; return nullptr; }
    node->strVal = table.value;

    if (expect(TOKEN_LPAREN, "expected '('").type == TOKEN_ERROR) { delete node; return nullptr; }

    do {
        AstNode *col = new AstNode(AST_COLUMN_DEF);
        Token name = expect(TOKEN_IDENTIFIER, "expected column name");
        if (name.type == TOKEN_ERROR) { delete col; delete node; return nullptr; }
        col->strVal = name.value;

        if (match(TOKEN_INTEGER_TYPE)) {
            col->colType = COL_TYPE_INTEGER;
        }
        else if (match(TOKEN_TEXT_TYPE)) {
            col->colType = COL_TYPE_TEXT;
        }
        else {
            col->colType = COL_TYPE_TEXT;
        }

        if (match(TOKEN_PRIMARY)) {
            if (expect(TOKEN_KEY, "expected KEY").type != TOKEN_ERROR) {
                col->isPrimaryKey = true;
            }
            else {
                delete col; delete node; return nullptr;
            }
        }

        node->children.push_back(col);
    } while (match(TOKEN_COMMA));

    if (expect(TOKEN_RPAREN, "expected ')'").type == TOKEN_ERROR) { delete node; return nullptr; }

    match(TOKEN_SEMICOLON);
    return node;
}

AstNode* Parser::parseDelete() {
    if (!match(TOKEN_DELETE)) return nullptr;
    if (expect(TOKEN_FROM, "expected FROM").type == TOKEN_ERROR) return nullptr;

    AstNode *node = new AstNode(AST_DELETE);
    Token table = expect(TOKEN_IDENTIFIER, "expected table name");
    if (table.type == TOKEN_ERROR) { delete node; return nullptr; }
    node->strVal = table.value;

    if (peek().type == TOKEN_WHERE) {
        node->left = parseWhereClause();
        if (!node->left) { delete node; return nullptr; }
    }

    match(TOKEN_SEMICOLON);
    return node;
}

AstNode* Parser::parseUpdate() {
    if (!match(TOKEN_UPDATE)) return nullptr;

    AstNode *node = new AstNode(AST_UPDATE);
    Token table = expect(TOKEN_IDENTIFIER, "expected table name");
    if (table.type == TOKEN_ERROR) { delete node; return nullptr; }
    node->strVal = table.value;

    if (expect(TOKEN_SET, "expected SET").type == TOKEN_ERROR) { delete node; return nullptr; }

    AstNode *assignment = new AstNode(AST_BINOP);
    assignment->op = OP_EQUAL;
    
    AstNode *colRef = new AstNode(AST_COLUMN_REF);
    Token col = expect(TOKEN_IDENTIFIER, "expected column name");
    if (col.type == TOKEN_ERROR) { delete colRef; delete assignment; delete node; return nullptr; }
    colRef->strVal = col.value;
    assignment->left = colRef;

    if (expect(TOKEN_EQ, "expected '='").type == TOKEN_ERROR) { delete assignment; delete node; return nullptr; }

    AstNode *val = parsePrimary();
    if (!val) { delete assignment; delete node; return nullptr; }
    assignment->right = val;

    node->left = assignment;

    if (peek().type == TOKEN_WHERE) {
        node->right = parseWhereClause();
        if (!node->right) { delete node; return nullptr; }
    }

    match(TOKEN_SEMICOLON);
    return node;
}

AstNode* Parser::parseTransaction() {
    TokenType t = peek().type;
    if (t != TOKEN_BEGIN && t != TOKEN_COMMIT && t != TOKEN_ROLLBACK) return nullptr;
    
    advance();
    AstNode *node = new AstNode(AST_TRANSACTION);
    if (t == TOKEN_BEGIN) node->intVal = 0;
    else if (t == TOKEN_COMMIT) node->intVal = 1;
    else if (t == TOKEN_ROLLBACK) node->intVal = 2;

    match(TOKEN_SEMICOLON);
    return node;
}

AstNode* Parser::parseWhereClause() {
    if (!match(TOKEN_WHERE)) return nullptr;
    return parseExpression();
}

AstNode* Parser::parseExpression() {
    AstNode *left = parsePrimary();
    if (!left) return nullptr;

    BinOpType opType;
    bool hasOp = true;

    TokenType t = peek().type;
    if (t == TOKEN_EQ) opType = OP_EQUAL;
    else if (t == TOKEN_NE) opType = OP_NOT_EQUAL;
    else if (t == TOKEN_LT) opType = OP_LESS_THAN;
    else if (t == TOKEN_GT) opType = OP_GREATER_THAN;
    else if (t == TOKEN_LE) opType = OP_LESS_EQUAL;
    else if (t == TOKEN_GE) opType = OP_GREATER_EQUAL;
    else hasOp = false;

    if (!hasOp) return left;

    advance();

    AstNode *right = parsePrimary();
    if (!right) { delete left; return nullptr; }

    AstNode *binop = new AstNode(AST_BINOP);
    binop->op = opType;
    binop->left = left;
    binop->right = right;

    while (peek().type == TOKEN_AND || peek().type == TOKEN_OR) {
        BinOpType chainOp = (peek().type == TOKEN_AND) ? OP_AND : OP_OR;
        advance();

        AstNode *rhs = parseExpression();
        if (!rhs) { delete binop; return nullptr; }

        AstNode *chain = new AstNode(AST_BINOP);
        chain->op = chainOp;
        chain->left = binop;
        chain->right = rhs;
        binop = chain;
    }

    return binop;
}

AstNode* Parser::parsePrimary() {
    Token t = peek();

    if (t.type == TOKEN_INTEGER_LITERAL) {
        advance();
        AstNode *node = new AstNode(AST_LITERAL_INT);
        node->intVal = t.intVal;
        return node;
    }

    if (t.type == TOKEN_STRING_LITERAL) {
        advance();
        AstNode *node = new AstNode(AST_LITERAL_STR);
        node->strVal = t.value;
        return node;
    }

    if (t.type == TOKEN_IDENTIFIER) {
        advance();
        AstNode *node = new AstNode(AST_COLUMN_REF);
        node->strVal = t.value;
        return node;
    }

    cerr<<"Parse error: unexpected token "<<tokenTypeName(t.type)<<"\n";
    return nullptr;
}

void Parser::printAst(AstNode *node, int indent) {
    if (!node) return;

    for (int i = 0; i < indent; i++) cout<<"  ";

    switch (node->type) {
        case AST_SELECT:
            cout<<"SELECT (table="<<(node->strVal.empty() ? "*" : node->strVal)<<")\n";
            break;
        case AST_INSERT:
            cout<<"INSERT (table="<<node->strVal<<")\n";
            break;
        case AST_CREATE_TABLE:
            cout<<"CREATE TABLE (name="<<node->strVal<<")\n";
            break;
        case AST_DELETE:
            cout<<"DELETE (table="<<node->strVal<<")\n";
            break;
        case AST_UPDATE:
            cout<<"UPDATE (table="<<node->strVal<<")\n";
            break;
        case AST_TRANSACTION:
            cout<<"TRANSACTION (type="<<node->intVal<<")\n";
            break;
        case AST_COLUMN_REF:
            cout<<"COLUMN_REF ("<<node->strVal<<")\n";
            break;
        case AST_LITERAL_INT:
            cout<<"INT ("<<node->intVal<<")\n";
            break;
        case AST_LITERAL_STR:
            cout<<"STR ('"<<node->strVal<<"')\n";
            break;
        case AST_BINOP:
            cout<<"BINOP (op="<<node->op<<")\n";
            break;
        case AST_COLUMN_DEF:
            cout<<"COLUMN_DEF ("<<node->strVal<<", type="<<node->colType<<", pk="<<node->isPrimaryKey<<")\n";
            break;
        case AST_ORDER_BY:
            cout<<"ORDER_BY ("<<node->strVal<<", "<<(node->ascending ? "ASC" : "DESC")<<")\n";
            break;
        default:
            cout<<"UNKNOWN\n";
            break;
    }

    for (AstNode *child : node->children) {
        printAst(child, indent + 1);
    }
    printAst(node->left, indent + 1);
    printAst(node->right, indent + 1);
}
