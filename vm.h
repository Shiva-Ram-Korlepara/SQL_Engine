#ifndef VM_H
#define VM_H

#include "Compiler.h"
#include "Cursor.h"
#include "Journal.h"

enum RegisterType {
    REG_NULL,
    REG_INT,
    REG_STR
};

class Register {
public:
    RegisterType type;
    int64_t intVal;
    string strVal;

    Register() {
        type = REG_NULL;
        intVal = 0;
    }
};

class ResultSet {
public:
    vector<vector<string>> rows;
    vector<string> colNames;
};

class VM {
private:
    Program *prog;
    Database *db;
    Journal *journal;

public:
    VM();
    ~VM();

    ResultSet execute(Program *p, Database *d, Journal *j);
    static void printResultSet(const ResultSet &rs);
};

#endif // VM_H
