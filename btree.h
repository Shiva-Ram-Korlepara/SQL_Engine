#ifndef BTREE_H
#define BTREE_H

#include "Pager.h"
#include <vector>

const int PAGE_TYPE_INTERNAL = 1;
const int PAGE_TYPE_LEAF = 2;

const int PAGE_HEADER_SIZE = 16;
const int CELL_HEADER_SIZE = 18;
const int MAX_CELLS_PER_PAGE = 50;

struct PageHeader {
    uint8_t pageType;
    uint8_t reserved;
    uint16_t nCells;
    uint16_t cellAreaStart;
    uint32_t rightChild;
    uint32_t rightSibling;
    uint16_t padding;
} __attribute__((packed));

struct DbHeader {
    char magic[DB_MAGIC_LEN];
    uint32_t pageCount;
    uint32_t firstTablePage;
    uint32_t freeListHead;
    uint32_t schemaVersion;
} __attribute__((packed));

class TableSchema {
public:
    string name;
    vector<string> colNames;
    vector<int> colTypes;
    int nColumns;
    int pkColIdx;
    uint32_t rootPage;
    int64_t nextRowId;
};

class ColumnValue {
public:
    int type; // 0=INTEGER, 1=TEXT
    int64_t intVal;
    string strVal;
};

class Row {
public:
    vector<ColumnValue> values;
};

class Database {
private:
    Pager *pager;
    vector<TableSchema> tables;
    string dbPath;
    bool inTransaction;

    void initHeader();
    void saveSchema();
    void loadSchema();

public:
    Database(const string &path);
    ~Database();

    bool createTable(const string &name, const vector<string> &colNames, const vector<int> &colTypes, int pkColIdx);
    TableSchema* findTable(const string &name);
    bool insertRow(TableSchema *table, Row &row);
    
    Pager* getPager() { return pager; }
    void setInTransaction(bool val) { inTransaction = val; }
    bool isInTransaction() { return inTransaction; }
    vector<TableSchema>& getTables() { return tables; }
    int getNumTables() { return tables.size(); }
};

int rowSerialize(Row &row, uint8_t *buf, int bufSize);
Row rowDeserialize(const uint8_t *buf, int bufSize);

bool btreeSeek(Pager *pager, uint32_t rootPage, int64_t key, uint32_t &outPage, int &outCellIdx);
bool btreeInsert(Pager *pager, uint32_t &rootPage, int64_t key, const uint8_t *data, int dataLen);
bool btreeDelete(Pager *pager, uint32_t rootPage, int64_t key);

typedef void (*RowCallback)(Row &row, void *ctx);
void btreeScan(Pager *pager, uint32_t rootPage, RowCallback cb, void *ctx);

#endif // BTREE_H
