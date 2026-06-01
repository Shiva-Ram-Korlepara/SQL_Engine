#ifndef COMPILER_H
#define COMPILER_H

#include "Parser.h"

enum Opcode {
    OP_OPEN_READ,
    OP_OPEN_WRITE,
    OP_SEEK_GE,
    OP_IDX_GT,
    OP_COLUMN,
    OP_INTEGER,
    OP_STRING,
    OP_EQ,
    OP_NE,
    OP_LT,
    OP_GT,
    OP_LE,
    OP_GE,
    OP_RESULT_ROW,
    OP_NEXT,
    OP_INSERT,
    OP_CREATE_TABLE,
    OP_DELETE,
    OP_UPDATE,
    OP_TRANSACTION,
    OP_HALT
};

class Instruction {
public:
    Opcode opcode;
    string tableName;
    int regDst;
    int regKey;
    int regStart;
    int nCols;
    int colIdx;
    int jumpAddr;
    long long intVal;
    string strVal;

    vector<string> colNames;
    vector<int> colTypes;
    int nColDefs;
    int pkColIdx;

    int nValues;

    Instruction() {
        opcode = OP_HALT;
        regDst = 0;
        regKey = 0;
        regStart = 0;
        nCols = 0;
        colIdx = 0;
        jumpAddr = 0;
        intVal = 0;
        nColDefs = 0;
        pkColIdx = -1;
        nValues = 0;
    }
};

class Program {
public:
    vector<Instruction> code;
};

class Compiler {
private:
    Program *prog;
    int nextReg;

    int allocateReg();
    void emit(const Instruction &inst);
    
    void compileSelect(AstNode *node);
    void compileInsert(AstNode *node);
    void compileCreateTable(AstNode *node);
    void compileDelete(AstNode *node);
    void compileUpdate(AstNode *node);
    void compileTransaction(AstNode *node);

    int compileExpr(AstNode *expr);
    void compileCondition(AstNode *cond, int jumpTargetOnFalse);

public:
    Compiler();
    ~Compiler();

    Program* compileAst(AstNode *ast);
    static void printProgram(Program *prog);
};

#endif // COMPILER_H
