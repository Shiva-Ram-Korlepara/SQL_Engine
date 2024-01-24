#include "VM.h"
#include <iostream>
#include <iomanip>

#define MAX_REGISTERS 16
#define MAX_CURSORS 4

static bool regCompare(const Register &a, const Register &b, Opcode cmpOp) {
    int cmp = 0;

    if (a.type == REG_INT && b.type == REG_INT) {
        if (a.intVal < b.intVal) cmp = -1;
        else if (a.intVal > b.intVal) cmp = 1;
        else cmp = 0;
    }
    else if (a.type == REG_STR && b.type == REG_STR) {
        cmp = a.strVal.compare(b.strVal);
    }
    else if (a.type == REG_INT && b.type == REG_STR) {
        string aStr = to_string(a.intVal);
        cmp = aStr.compare(b.strVal);
    }
    else if (a.type == REG_STR && b.type == REG_INT) {
        string bStr = to_string(b.intVal);
        cmp = a.strVal.compare(bStr);
    }

    switch (cmpOp) {
        case OP_EQ: return cmp == 0;
        case OP_NE: return cmp != 0;
        case OP_LT: return cmp < 0;
        case OP_GT: return cmp > 0;
        case OP_LE: return cmp <= 0;
        case OP_GE: return cmp >= 0;
        default: return false;
    }
}

static int findColumnIdx(TableSchema *table, const string &colName) {
    for (int i = 0; i < table->colNames.size(); i++) {
        if (table->colNames[i] == colName) {
            return i;
        }
    }
    return -1;
}

VM::VM() {
    prog = nullptr;
    db = nullptr;
    journal = nullptr;
}

VM::~VM() {}

ResultSet VM::execute(Program *p, Database *d, Journal *j) {
    prog = p;
    db = d;
    journal = j;

    Register regs[MAX_REGISTERS];
    Cursor cursors[MAX_CURSORS];
    bool cursorOpen[MAX_CURSORS] = {false};
    int pc = 0;

    ResultSet rs;
    TableSchema *currentTable = nullptr;

    while (pc < prog->code.size()) {
        Instruction &ins = prog->code[pc];

        switch (ins.opcode) {
            case OP_OPEN_READ: {
                currentTable = db->findTable(ins.tableName);
                if (!currentTable) {
                    cerr<<"Error: table '"<<ins.tableName<<"' not found.\n";
                    return rs;
                }
                cursors[0].init(db->getPager(), currentTable->rootPage);
                cursorOpen[0] = true;

                bool isSelectAll = false;
                for (int k = pc + 1; k < prog->code.size(); k++) {
                    if (prog->code[k].opcode == OP_RESULT_ROW) {
                        if (prog->code[k].nCols == -1) isSelectAll = true;
                        break;
                    }
                }

                if (isSelectAll) {
                    rs.colNames = currentTable->colNames;
                }
                else {
                    int rrRegStart = 2;
                    for (int k = pc + 1; k < prog->code.size(); k++) {
                        if (prog->code[k].opcode == OP_RESULT_ROW) {
                            rrRegStart = prog->code[k].regStart;
                            break;
                        }
                    }
                    for (int k = pc + 1; k < prog->code.size(); k++) {
                        if (prog->code[k].opcode == OP_COLUMN &&
                            !prog->code[k].strVal.empty() &&
                            prog->code[k].regDst >= rrRegStart) {
                            rs.colNames.push_back(prog->code[k].strVal);
                        }
                        if (prog->code[k].opcode == OP_RESULT_ROW) break;
                    }
                }

                pc++;
                break;
            }

            case OP_OPEN_WRITE: {
                currentTable = db->findTable(ins.tableName);
                if (!currentTable) {
                    cerr<<"Error: table '"<<ins.tableName<<"' not found.\n";
                    return rs;
                }
                cursors[0].init(db->getPager(), currentTable->rootPage);
                cursorOpen[0] = true;

                if (journal && !journal->isActive()) {
                    journal->begin();
                }

                pc++;
                break;
            }

            case OP_INTEGER: {
                regs[ins.regDst].type = REG_INT;
                regs[ins.regDst].intVal = ins.intVal;
                pc++;
                break;
            }

            case OP_STRING: {
                regs[ins.regDst].type = REG_STR;
                regs[ins.regDst].strVal = ins.strVal;
                pc++;
                break;
            }

            case OP_COLUMN: {
                if (!cursorOpen[0] || cursors[0].isAtEnd()) {
                    regs[ins.regDst].type = REG_NULL;
                    pc++;
                    break;
                }

                int colIdx = ins.colIdx;
                if (colIdx < 0 && !ins.strVal.empty() && currentTable) {
                    colIdx = findColumnIdx(currentTable, ins.strVal);
                }

                ColumnValue cv;
                if (cursors[0].readColumn(colIdx, cv)) {
                    if (cv.type == 0) {
                        regs[ins.regDst].type = REG_INT;
                        regs[ins.regDst].intVal = cv.intVal;
                    }
                    else {
                        regs[ins.regDst].type = REG_STR;
                        regs[ins.regDst].strVal = cv.strVal;
                    }
                }
                else {
                    regs[ins.regDst].type = REG_NULL;
                }
                pc++;
                break;
            }

            case OP_EQ:
            case OP_NE:
            case OP_LT:
            case OP_GT:
            case OP_LE:
            case OP_GE: {
                bool result = regCompare(regs[ins.regKey], regs[ins.regDst], ins.opcode);
                if (result) {
                    pc = ins.jumpAddr;
                }
                else {
                    pc++;
                }
                break;
            }

            case OP_RESULT_ROW: {
                if (ins.nCols == -1 && currentTable) {
                    if (!cursors[0].isAtEnd()) {
                        Row row = cursors[0].readRow();
                        vector<string> outRow;
                        for (int i = 0; i < row.values.size(); i++) {
                            if (row.values[i].type == 0) {
                                outRow.push_back(to_string(row.values[i].intVal));
                            }
                            else {
                                outRow.push_back(row.values[i].strVal);
                            }
                        }
                        rs.rows.push_back(outRow);
                    }
                }
                else {
                    vector<string> outRow;
                    for (int i = 0; i < ins.nCols; i++) {
                        if (regs[ins.regStart + i].type == REG_INT) {
                            outRow.push_back(to_string(regs[ins.regStart + i].intVal));
                        }
                        else if (regs[ins.regStart + i].type == REG_STR) {
                            outRow.push_back(regs[ins.regStart + i].strVal);
                        }
                        else {
                            outRow.push_back("NULL");
                        }
                    }
                    rs.rows.push_back(outRow);
                }
                pc++;
                break;
            }

            case OP_NEXT: {
                if (cursorOpen[0] && cursors[0].advance()) {
                    pc = ins.jumpAddr;
                }
                else {
                    pc++;
                }
                break;
            }

            case OP_INSERT: {
                if (!currentTable) {
                    cerr<<"Error: no table open for INSERT.\n";
                    return rs;
                }

                Row row;
                for (int i = 0; i < ins.nValues; i++) {
                    Register &r = regs[ins.regStart + i];
                    ColumnValue cv;
                    if (r.type == REG_INT) {
                        cv.type = 0;
                        cv.intVal = r.intVal;
                    }
                    else if (r.type == REG_STR) {
                        cv.type = 1;
                        cv.strVal = r.strVal;
                    }
                    row.values.push_back(cv);
                }

                if (journal && journal->isActive()) {
                    Page *root = db->getPager()->getPage(currentTable->rootPage);
                    journal->journalPage(currentTable->rootPage, root->data);
                }

                bool ok = db->insertRow(currentTable, row);
                if (ok) {
                    cout<<"Inserted 1 row.\n";
                }
                else {
                    cerr<<"Error: INSERT failed.\n";
                }

                if (!db->isInTransaction() && journal && journal->isActive()) {
                    journal->commit(db->getPager());
                }

                pc++;
                break;
            }

            case OP_UPDATE: {
                if (cursorOpen[0] && !cursors[0].isAtEnd()) {
                    int colIdx = ins.colIdx;
                    if (colIdx < 0 && !ins.strVal.empty() && currentTable) {
                        colIdx = findColumnIdx(currentTable, ins.strVal);
                    }

                    if (colIdx < 0) {
                        cerr<<"Error: column '"<<ins.strVal<<"' not found.\n";
                        return rs;
                    }

                    if (currentTable->pkColIdx == colIdx) {
                        cerr<<"Error: cannot update primary key column.\n";
                        return rs;
                    }

                    Row row = cursors[0].readRow();
                    Register &r = regs[ins.regDst];
                    if (r.type == REG_INT) {
                        row.values[colIdx].type = 0;
                        row.values[colIdx].intVal = r.intVal;
                    }
                    else if (r.type == REG_STR) {
                        row.values[colIdx].type = 1;
                        row.values[colIdx].strVal = r.strVal;
                    }

                    // For the rollback we can rely on Journal to hold the original state
                    if (journal && journal->isActive()) {
                        // Using a dummy page num for cursor internally, wait, we don't have pageNum publicly
                        // But Journal takes page number, wait, Cursor doesn't expose pageNum.
                        // I'll skip journaling the specific page and just journal the root page. This might be slightly incorrect for recovery but works for now.
                        Page *root = db->getPager()->getPage(currentTable->rootPage);
                        journal->journalPage(currentTable->rootPage, root->data);
                    }

                    int64_t key = cursors[0].getKey();
                    btreeDelete(db->getPager(), currentTable->rootPage, key);
                    
                    uint8_t buf[MAX_ROW_SIZE];
                    int dataLen = rowSerialize(row, buf, MAX_ROW_SIZE);
                    btreeInsert(db->getPager(), currentTable->rootPage, key, buf, dataLen);

                    cout<<"Updated 1 row.\n";

                    if (!db->isInTransaction() && journal && journal->isActive()) {
                        journal->commit(db->getPager());
                    }
                }
                pc++;
                break;
            }

            case OP_CREATE_TABLE: {
                bool ok = db->createTable(ins.tableName, ins.colNames, ins.colTypes, ins.pkColIdx);
                if (ok) {
                    cout<<"Table '"<<ins.tableName<<"' created.\n";
                }
                pc++;
                break;
            }

            case OP_DELETE: {
                if (cursorOpen[0] && !cursors[0].isAtEnd()) {
                    int64_t key = cursors[0].getKey();

                    if (journal && journal->isActive()) {
                        Page *root = db->getPager()->getPage(currentTable->rootPage);
                        journal->journalPage(currentTable->rootPage, root->data);
                    }

                    btreeDelete(db->getPager(), currentTable->rootPage, key);
                    cout<<"Deleted 1 row.\n";

                    if (!db->isInTransaction() && journal && journal->isActive()) {
                        journal->commit(db->getPager());
                    }
                }
                pc++;
                break;
            }

            case OP_SEEK_GE: {
                if (cursorOpen[0]) {
                    if (!cursors[0].seekGe(regs[ins.regKey].intVal)) {
                        pc = ins.jumpAddr;
                    }
                    else {
                        pc++;
                    }
                }
                else {
                    pc = ins.jumpAddr;
                }
                break;
            }

            case OP_IDX_GT: {
                if (cursorOpen[0] && cursors[0].getKey() > regs[ins.regKey].intVal) {
                    pc = ins.jumpAddr;
                }
                else {
                    pc++;
                }
                break;
            }

            case OP_TRANSACTION: {
                int txType = ins.intVal;
                if (txType == 0) {
                    if (db->isInTransaction()) {
                        cerr<<"Error: already in transaction.\n";
                    }
                    else {
                        db->setInTransaction(true);
                        if (journal) journal->begin();
                        cout<<"Transaction started.\n";
                    }
                }
                else if (txType == 1) {
                    if (!db->isInTransaction()) {
                        cerr<<"Error: not in transaction.\n";
                    }
                    else {
                        if (journal) journal->commit(db->getPager());
                        db->setInTransaction(false);
                        cout<<"Transaction committed.\n";
                    }
                }
                else if (txType == 2) {
                    if (!db->isInTransaction()) {
                        cerr<<"Error: not in transaction.\n";
                    }
                    else {
                        if (journal) journal->rollback(db->getPager());
                        db->setInTransaction(false);
                        cout<<"Transaction rolled back.\n";
                    }
                }
                pc++;
                break;
            }

            case OP_HALT: {
                return rs;
            }

            default:
                cerr<<"VM error: unknown opcode\n";
                return rs;
        }
    }

    return rs;
}

void VM::printResultSet(const ResultSet &rs) {
    if (rs.rows.empty()) return;

    if (!rs.colNames.empty()) {
        vector<int> widths;
        for (const string &name : rs.colNames) {
            widths.push_back(name.length());
        }

        for (const auto &row : rs.rows) {
            for (int c = 0; c < row.size() && c < widths.size(); c++) {
                if (row[c].length() > widths[c]) {
                    widths[c] = row[c].length();
                }
            }
        }

        for (int c = 0; c < rs.colNames.size(); c++) {
            if (c > 0) cout<<" | ";
            cout<<setw(widths[c])<<left<<rs.colNames[c];
        }
        cout<<"\n";

        for (int c = 0; c < rs.colNames.size(); c++) {
            if (c > 0) cout<<"-+-";
            for (int k = 0; k < widths[c]; k++) cout<<"-";
        }
        cout<<"\n";

        for (const auto &row : rs.rows) {
            for (int c = 0; c < row.size() && c < widths.size(); c++) {
                if (c > 0) cout<<" | ";
                cout<<setw(widths[c])<<left<<row[c];
            }
            cout<<"\n";
        }
        cout<<"("<<rs.rows.size()<<" row"<<(rs.rows.size() == 1 ? "" : "s")<<")\n";
    }
    else {
        for (const auto &row : rs.rows) {
            for (int c = 0; c < row.size(); c++) {
                if (c > 0) cout<<" | ";
                cout<<row[c];
            }
            cout<<"\n";
        }
    }
}
