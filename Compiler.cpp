#include "Compiler.h"

Compiler::Compiler() {
    prog = new Program();
    nextReg = 0;
}

Compiler::~Compiler() {
    if (prog) {
        delete prog;
    }
}

int Compiler::allocateReg() {
    return nextReg++;
}

void Compiler::emit(const Instruction &inst) {
    prog->code.push_back(inst);
}

Program* Compiler::compileAst(AstNode *ast) {
    if (!ast) return nullptr;

    switch (ast->type) {
        case AST_SELECT: compileSelect(ast); break;
        case AST_INSERT: compileInsert(ast); break;
        case AST_CREATE_TABLE: compileCreateTable(ast); break;
        case AST_DELETE: compileDelete(ast); break;
        case AST_UPDATE: compileUpdate(ast); break;
        case AST_TRANSACTION: compileTransaction(ast); break;
        default:
            cerr<<"Compiler error: unsupported AST type\n";
            return nullptr;
    }

    return prog;
}

void Compiler::compileSelect(AstNode *ast) {
    Instruction open;
    open.opcode = OP_OPEN_READ;
    open.tableName = ast->strVal;
    emit(open);

    int nOutCols = ast->children.empty() ? -1 : ast->children.size();
    int loopTop = prog->code.size();
    int skipAddr = -1;

    if (ast->left) {
        AstNode *where = ast->left;
        if (where->type == AST_BINOP) {
            if (where->left && where->left->type == AST_COLUMN_REF) {
                Instruction col;
                col.opcode = OP_COLUMN;
                col.colIdx = -1;
                col.strVal = where->left->strVal;
                col.regDst = 0;
                emit(col);
            }

            if (where->right) {
                if (where->right->type == AST_LITERAL_INT) {
                    Instruction lit;
                    lit.opcode = OP_INTEGER;
                    lit.intVal = where->right->intVal;
                    lit.regDst = 1;
                    emit(lit);
                }
                else if (where->right->type == AST_LITERAL_STR) {
                    Instruction lit;
                    lit.opcode = OP_STRING;
                    lit.strVal = where->right->strVal;
                    lit.regDst = 1;
                    emit(lit);
                }
            }

            Opcode cmpOp;
            switch (where->op) {
                case OP_EQUAL: cmpOp = OP_NE; break;
                case OP_NOT_EQUAL: cmpOp = OP_EQ; break;
                case OP_LESS_THAN: cmpOp = OP_GE; break;
                case OP_GREATER_THAN: cmpOp = OP_LE; break;
                case OP_LESS_EQUAL: cmpOp = OP_GT; break;
                case OP_GREATER_EQUAL: cmpOp = OP_LT; break;
                default: cmpOp = OP_NE; break;
            }

            Instruction cmp;
            cmp.opcode = cmpOp;
            cmp.regKey = 0;
            cmp.regDst = 1;
            skipAddr = prog->code.size();
            emit(cmp);
        }
    }

    if (nOutCols == -1) {
        Instruction rr;
        rr.opcode = OP_RESULT_ROW;
        rr.regStart = 0;
        rr.nCols = -1;
        emit(rr);
    }
    else {
        for (int i = 0; i < nOutCols; i++) {
            Instruction col;
            col.opcode = OP_COLUMN;
            col.colIdx = -1;
            col.strVal = ast->children[i]->strVal;
            col.regDst = 2 + i;
            emit(col);
        }

        Instruction rr;
        rr.opcode = OP_RESULT_ROW;
        rr.regStart = 2;
        rr.nCols = nOutCols;
        emit(rr);
    }

    if (skipAddr >= 0) {
        prog->code[skipAddr].jumpAddr = prog->code.size();
    }

    Instruction next;
    next.opcode = OP_NEXT;
    next.jumpAddr = loopTop;
    emit(next);

    Instruction halt;
    halt.opcode = OP_HALT;
    emit(halt);
}

void Compiler::compileInsert(AstNode *ast) {
    Instruction open;
    open.opcode = OP_OPEN_WRITE;
    open.tableName = ast->strVal;
    emit(open);

    for (int i = 0; i < ast->children.size(); i++) {
        AstNode *val = ast->children[i];
        if (val->type == AST_LITERAL_INT) {
            Instruction lit;
            lit.opcode = OP_INTEGER;
            lit.intVal = val->intVal;
            lit.regDst = i;
            emit(lit);
        }
        else if (val->type == AST_LITERAL_STR) {
            Instruction lit;
            lit.opcode = OP_STRING;
            lit.strVal = val->strVal;
            lit.regDst = i;
            emit(lit);
        }
    }

    Instruction ins;
    ins.opcode = OP_INSERT;
    ins.regStart = 0;
    ins.nValues = ast->children.size();
    emit(ins);

    Instruction halt;
    halt.opcode = OP_HALT;
    emit(halt);
}

void Compiler::compileCreateTable(AstNode *ast) {
    Instruction ins;
    ins.opcode = OP_CREATE_TABLE;
    ins.tableName = ast->strVal;
    ins.nColDefs = ast->children.size();
    ins.pkColIdx = -1;

    for (int i = 0; i < ast->children.size(); i++) {
        ins.colNames.push_back(ast->children[i]->strVal);
        ins.colTypes.push_back(ast->children[i]->colType);
        if (ast->children[i]->isPrimaryKey) {
            ins.pkColIdx = i;
        }
    }

    emit(ins);

    Instruction halt;
    halt.opcode = OP_HALT;
    emit(halt);
}

void Compiler::compileDelete(AstNode *ast) {
    Instruction open;
    open.opcode = OP_OPEN_WRITE;
    open.tableName = ast->strVal;
    emit(open);

    int loopTop = prog->code.size();
    int skipAddr = -1;

    if (ast->left) {
        AstNode *where = ast->left;
        if (where->type == AST_BINOP) {
            if (where->left && where->left->type == AST_COLUMN_REF) {
                Instruction col;
                col.opcode = OP_COLUMN;
                col.colIdx = -1;
                col.strVal = where->left->strVal;
                col.regDst = 0;
                emit(col);
            }
            if (where->right) {
                if (where->right->type == AST_LITERAL_INT) {
                    Instruction lit;
                    lit.opcode = OP_INTEGER;
                    lit.intVal = where->right->intVal;
                    lit.regDst = 1;
                    emit(lit);
                }
                else if (where->right->type == AST_LITERAL_STR) {
                    Instruction lit;
                    lit.opcode = OP_STRING;
                    lit.strVal = where->right->strVal;
                    lit.regDst = 1;
                    emit(lit);
                }
            }

            Opcode cmpOp;
            switch (where->op) {
                case OP_EQUAL: cmpOp = OP_NE; break;
                case OP_NOT_EQUAL: cmpOp = OP_EQ; break;
                case OP_LESS_THAN: cmpOp = OP_GE; break;
                case OP_GREATER_THAN: cmpOp = OP_LE; break;
                case OP_LESS_EQUAL: cmpOp = OP_GT; break;
                case OP_GREATER_EQUAL: cmpOp = OP_LT; break;
                default: cmpOp = OP_NE; break;
            }

            Instruction cmp;
            cmp.opcode = cmpOp;
            cmp.regKey = 0;
            cmp.regDst = 1;
            skipAddr = prog->code.size();
            emit(cmp);
        }
    }

    Instruction del;
    del.opcode = OP_DELETE;
    emit(del);

    if (skipAddr >= 0) {
        prog->code[skipAddr].jumpAddr = prog->code.size();
    }

    Instruction next;
    next.opcode = OP_NEXT;
    next.jumpAddr = loopTop;
    emit(next);

    Instruction halt;
    halt.opcode = OP_HALT;
    emit(halt);
}

void Compiler::compileUpdate(AstNode *ast) {
    Instruction open;
    open.opcode = OP_OPEN_WRITE;
    open.tableName = ast->strVal;
    emit(open);

    int loopTop = prog->code.size();
    int skipAddr = -1;

    if (ast->right) {
        AstNode *where = ast->right;
        if (where->type == AST_BINOP) {
            if (where->left && where->left->type == AST_COLUMN_REF) {
                Instruction col;
                col.opcode = OP_COLUMN;
                col.colIdx = -1;
                col.strVal = where->left->strVal;
                col.regDst = 0;
                emit(col);
            }
            if (where->right) {
                if (where->right->type == AST_LITERAL_INT) {
                    Instruction lit;
                    lit.opcode = OP_INTEGER;
                    lit.intVal = where->right->intVal;
                    lit.regDst = 1;
                    emit(lit);
                }
                else if (where->right->type == AST_LITERAL_STR) {
                    Instruction lit;
                    lit.opcode = OP_STRING;
                    lit.strVal = where->right->strVal;
                    lit.regDst = 1;
                    emit(lit);
                }
            }

            Opcode cmpOp;
            switch (where->op) {
                case OP_EQUAL: cmpOp = OP_NE; break;
                case OP_NOT_EQUAL: cmpOp = OP_EQ; break;
                case OP_LESS_THAN: cmpOp = OP_GE; break;
                case OP_GREATER_THAN: cmpOp = OP_LE; break;
                case OP_LESS_EQUAL: cmpOp = OP_GT; break;
                case OP_GREATER_EQUAL: cmpOp = OP_LT; break;
                default: cmpOp = OP_NE; break;
            }

            Instruction cmp;
            cmp.opcode = cmpOp;
            cmp.regKey = 0;
            cmp.regDst = 1;
            skipAddr = prog->code.size();
            emit(cmp);
        }
    }

    AstNode *assignment = ast->left;
    AstNode *expr = assignment->right;
    if (expr->type == AST_LITERAL_INT) {
        Instruction lit;
        lit.opcode = OP_INTEGER;
        lit.intVal = expr->intVal;
        lit.regDst = 2;
        emit(lit);
    }
    else if (expr->type == AST_LITERAL_STR) {
        Instruction lit;
        lit.opcode = OP_STRING;
        lit.strVal = expr->strVal;
        lit.regDst = 2;
        emit(lit);
    }

    Instruction upd;
    upd.opcode = OP_UPDATE;
    upd.strVal = assignment->left->strVal;
    upd.colIdx = -1;
    upd.regDst = 2;
    emit(upd);

    if (skipAddr >= 0) {
        prog->code[skipAddr].jumpAddr = prog->code.size();
    }

    Instruction next;
    next.opcode = OP_NEXT;
    next.jumpAddr = loopTop;
    emit(next);

    Instruction halt;
    halt.opcode = OP_HALT;
    emit(halt);
}

void Compiler::compileTransaction(AstNode *ast) {
    Instruction tx;
    tx.opcode = OP_TRANSACTION;
    tx.intVal = ast->intVal;
    emit(tx);

    Instruction halt;
    halt.opcode = OP_HALT;
    emit(halt);
}

void Compiler::printProgram(Program *prog) {
    // Left out for brevity, can be re-added if necessary for debugging.
}
