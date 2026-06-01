#ifndef CURSOR_H
#define CURSOR_H

#include "BTree.h"

class Cursor {
private:
    Pager *pager;
    uint32_t rootPage;
    uint32_t pageNum;
    int cellIdx;
    bool atEnd;
    int64_t currentKey;

    struct Ancestor {
        uint32_t pageNum;
        int cellIdx;
    };
    
    Ancestor ancestors[8];
    int ancestorDepth;

    void descendToFirst(uint32_t page);

public:
    Cursor();
    ~Cursor();

    void init(Pager *p, uint32_t root);
    bool advance();
    bool seekGe(int64_t targetKey);
    bool readColumn(int colIdx, ColumnValue &out);
    Row readRow();
    int64_t getKey() { return currentKey; }
    bool isAtEnd() { return atEnd; }
};

#endif // CURSOR_H
