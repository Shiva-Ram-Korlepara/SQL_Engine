#include "BTree.h"
#include <cstring>

static PageHeader* getPageHeader(Page *page) {
    return (PageHeader*)page->data;
}

static uint16_t* cellOffsets(Page *page) {
    return (uint16_t*)(page->data + sizeof(PageHeader));
}

class CellView {
public:
    int64_t key;
    uint16_t dataSize;
    uint32_t childPage;
    uint8_t *data;
};

static int leafCellSize(int dataLen) {
    return 8 + 2 + dataLen;
}

static int internalCellSize() {
    return 8 + 4;
}

static CellView readLeafCell(Page *page, int cellIdx) {
    CellView cell;
    uint16_t *offsets = cellOffsets(page);
    uint8_t *ptr = page->data + offsets[cellIdx];

    memcpy(&cell.key, ptr, 8); ptr += 8;
    memcpy(&cell.dataSize, ptr, 2); ptr += 2;
    cell.data = ptr;
    cell.childPage = 0;
    return cell;
}

static CellView readInternalCell(Page *page, int cellIdx) {
    CellView cell;
    uint16_t *offsets = cellOffsets(page);
    uint8_t *ptr = page->data + offsets[cellIdx];

    memcpy(&cell.key, ptr, 8); ptr += 8;
    memcpy(&cell.childPage, ptr, 4);
    cell.dataSize = 0;
    cell.data = nullptr;
    return cell;
}

static void initLeafPage(Page *page) {
    memset(page->data, 0, PAGE_SIZE);
    PageHeader *hdr = getPageHeader(page);
    hdr->pageType = PAGE_TYPE_LEAF;
    hdr->nCells = 0;
    hdr->cellAreaStart = PAGE_SIZE;
    hdr->rightChild = 0;
    hdr->rightSibling = 0;
}

static void initInternalPage(Page *page) {
    memset(page->data, 0, PAGE_SIZE);
    PageHeader *hdr = getPageHeader(page);
    hdr->pageType = PAGE_TYPE_INTERNAL;
    hdr->nCells = 0;
    hdr->cellAreaStart = PAGE_SIZE;
    hdr->rightChild = 0;
    hdr->rightSibling = 0;
}

static int binarySearchLeaf(Page *page, int64_t key) {
    PageHeader *hdr = getPageHeader(page);
    int lo = 0, hi = hdr->nCells - 1;

    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        CellView c = readLeafCell(page, mid);
        if (c.key == key) return mid;
        else if (c.key < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return lo;
}

static int binarySearchInternal(Page *page, int64_t key) {
    PageHeader *hdr = getPageHeader(page);
    int lo = 0, hi = hdr->nCells - 1;

    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        CellView c = readInternalCell(page, mid);
        if (c.key == key) return mid;
        else if (c.key < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return lo;
}

static bool pageHasSpace(Page *page, int cellTotalSize) {
    PageHeader *hdr = getPageHeader(page);
    int usedByOffsets = sizeof(PageHeader) + (hdr->nCells + 1) * sizeof(uint16_t);
    int available = hdr->cellAreaStart - usedByOffsets;
    return available >= cellTotalSize + (int)sizeof(uint16_t);
}

static void leafInsertCell(Page *page, int cellIdx, int64_t key, const uint8_t *data, int dataLen) {
    PageHeader *hdr = getPageHeader(page);
    int cellSize = leafCellSize(dataLen);

    hdr->cellAreaStart -= cellSize;
    uint8_t *ptr = page->data + hdr->cellAreaStart;

    memcpy(ptr, &key, 8); ptr += 8;
    uint16_t dsize = (uint16_t)dataLen;
    memcpy(ptr, &dsize, 2); ptr += 2;
    if (dataLen > 0 && data) {
        memcpy(ptr, data, dataLen);
    }

    uint16_t *offsets = cellOffsets(page);
    for (int i = hdr->nCells; i > cellIdx; i--) {
        offsets[i] = offsets[i - 1];
    }
    offsets[cellIdx] = hdr->cellAreaStart;

    hdr->nCells++;
}

static void internalInsertCell(Page *page, int cellIdx, int64_t key, uint32_t childPage) {
    PageHeader *hdr = getPageHeader(page);
    int cellSize = internalCellSize();

    hdr->cellAreaStart -= cellSize;
    uint8_t *ptr = page->data + hdr->cellAreaStart;

    memcpy(ptr, &key, 8); ptr += 8;
    memcpy(ptr, &childPage, 4);

    uint16_t *offsets = cellOffsets(page);
    for (int i = hdr->nCells; i > cellIdx; i--) {
        offsets[i] = offsets[i - 1];
    }
    offsets[cellIdx] = hdr->cellAreaStart;

    hdr->nCells++;
}

bool btreeSeek(Pager *pager, uint32_t rootPage, int64_t key, uint32_t &outPage, int &outCellIdx) {
    uint32_t pageNum = rootPage;

    while (true) {
        Page *page = pager->getPage(pageNum);
        PageHeader *hdr = getPageHeader(page);

        if (hdr->pageType == PAGE_TYPE_LEAF) {
            outPage = pageNum;
            outCellIdx = binarySearchLeaf(page, key);
            return true;
        }

        int childIdx = binarySearchInternal(page, key);

        if (childIdx >= hdr->nCells) {
            pageNum = hdr->rightChild;
        }
        else {
            CellView c = readInternalCell(page, childIdx);
            if (key < c.key) {
                pageNum = c.childPage;
            }
            else {
                if (childIdx + 1 >= hdr->nCells) {
                    pageNum = hdr->rightChild;
                }
                else {
                    CellView next = readInternalCell(page, childIdx + 1);
                    pageNum = next.childPage;
                }
            }
        }
    }
}

static bool leafSplitAndInsert(Pager *pager, uint32_t &rootPage, uint32_t leafPageNum, int cellIdx, int64_t key, const uint8_t *data, int dataLen) {
    Page *oldPage = pager->getPage(leafPageNum);
    PageHeader *oldHdr = getPageHeader(oldPage);

    uint32_t newPageNum = pager->allocatePage();
    Page *newPage = pager->getPage(newPageNum);
    initLeafPage(newPage);

    int total = oldHdr->nCells + 1;

    struct TempCell { int64_t key; uint8_t *data; int dataLen; bool isNew; };
    vector<TempCell> temp(total);

    int j = 0;
    for (int i = 0; i < oldHdr->nCells; i++) {
        if (j == cellIdx) {
            temp[j].key = key;
            temp[j].data = (uint8_t*)data;
            temp[j].dataLen = dataLen;
            temp[j].isNew = true;
            j++;
        }
        CellView cv = readLeafCell(oldPage, i);
        temp[j].key = cv.key;
        temp[j].data = cv.data;
        temp[j].dataLen = cv.dataSize;
        temp[j].isNew = false;
        j++;
    }
    if (j == cellIdx) {
        temp[j].key = key;
        temp[j].data = (uint8_t*)data;
        temp[j].dataLen = dataLen;
        temp[j].isNew = true;
    }

    int mid = total / 2;

    uint32_t oldRightSibling = oldHdr->rightSibling;
    initLeafPage(oldPage);

    for (int i = 0; i < mid; i++) {
        leafInsertCell(oldPage, i, temp[i].key, temp[i].data, temp[i].dataLen);
    }

    for (int i = mid; i < total; i++) {
        leafInsertCell(newPage, i - mid, temp[i].key, temp[i].data, temp[i].dataLen);
    }

    PageHeader *oldH = getPageHeader(oldPage);
    PageHeader *newH = getPageHeader(newPage);
    oldH->rightSibling = newPageNum;
    newH->rightSibling = oldRightSibling;

    pager->markDirty(leafPageNum);
    pager->markDirty(newPageNum);

    int64_t promotedKey = temp[mid].key;

    if (leafPageNum == rootPage) {
        uint32_t newRootNum = pager->allocatePage();
        Page *newRoot = pager->getPage(newRootNum);
        initInternalPage(newRoot);

        internalInsertCell(newRoot, 0, promotedKey, leafPageNum);
        PageHeader *rootHdr = getPageHeader(newRoot);
        rootHdr->rightChild = newPageNum;

        pager->markDirty(newRootNum);
        rootPage = newRootNum;
    }
    else {
        uint32_t newRootNum = pager->allocatePage();
        Page *newRoot = pager->getPage(newRootNum);
        initInternalPage(newRoot);

        internalInsertCell(newRoot, 0, promotedKey, leafPageNum);
        PageHeader *rootHdr = getPageHeader(newRoot);
        rootHdr->rightChild = newPageNum;

        pager->markDirty(newRootNum);
        rootPage = newRootNum;
    }

    return true;
}

bool btreeInsert(Pager *pager, uint32_t &rootPage, int64_t key, const uint8_t *data, int dataLen) {
    uint32_t leafPageNum;
    int cellIdx;

    btreeSeek(pager, rootPage, key, leafPageNum, cellIdx);

    Page *leaf = pager->getPage(leafPageNum);

    if (pageHasSpace(leaf, leafCellSize(dataLen))) {
        leafInsertCell(leaf, cellIdx, key, data, dataLen);
        pager->markDirty(leafPageNum);
        return true;
    }
    else {
        return leafSplitAndInsert(pager, rootPage, leafPageNum, cellIdx, key, data, dataLen);
    }
}

static void scanLeaf(Pager *pager, uint32_t pageNum, RowCallback cb, void *ctx) {
    while (pageNum != 0) {
        Page *page = pager->getPage(pageNum);
        PageHeader *hdr = getPageHeader(page);

        if (hdr->pageType != PAGE_TYPE_LEAF) break;

        for (int i = 0; i < hdr->nCells; i++) {
            CellView cv = readLeafCell(page, i);
            Row row = rowDeserialize(cv.data, cv.dataSize);
            cb(row, ctx);
        }

        pageNum = hdr->rightSibling;
    }
}

static void findLeftmostLeaf(Pager *pager, uint32_t pageNum, uint32_t &out) {
    Page *page = pager->getPage(pageNum);
    PageHeader *hdr = getPageHeader(page);

    if (hdr->pageType == PAGE_TYPE_LEAF) {
        out = pageNum;
        return;
    }

    if (hdr->nCells > 0) {
        CellView c = readInternalCell(page, 0);
        findLeftmostLeaf(pager, c.childPage, out);
    }
    else if (hdr->rightChild != 0) {
        findLeftmostLeaf(pager, hdr->rightChild, out);
    }
}

void btreeScan(Pager *pager, uint32_t rootPage, RowCallback cb, void *ctx) {
    if (rootPage == 0) return;

    Page *root = pager->getPage(rootPage);
    PageHeader *hdr = getPageHeader(root);

    if (hdr->pageType == PAGE_TYPE_LEAF) {
        scanLeaf(pager, rootPage, cb, ctx);
    }
    else {
        uint32_t leaf;
        findLeftmostLeaf(pager, rootPage, leaf);
        scanLeaf(pager, leaf, cb, ctx);
    }
}

bool btreeDelete(Pager *pager, uint32_t rootPage, int64_t key) {
    uint32_t leafPageNum;
    int cellIdx;

    btreeSeek(pager, rootPage, key, leafPageNum, cellIdx);

    Page *page = pager->getPage(leafPageNum);
    PageHeader *hdr = getPageHeader(page);

    if (cellIdx >= hdr->nCells) return false;

    CellView cv = readLeafCell(page, cellIdx);
    if (cv.key != key) return false;

    uint16_t *offsets = cellOffsets(page);
    for (int i = cellIdx; i < hdr->nCells - 1; i++) {
        offsets[i] = offsets[i + 1];
    }
    hdr->nCells--;

    pager->markDirty(leafPageNum);
    return true;
}

int rowSerialize(Row &row, uint8_t *buf, int bufSize) {
    uint8_t *ptr = buf;

    uint16_t nCols = (uint16_t)row.values.size();
    memcpy(ptr, &nCols, 2); ptr += 2;

    for (int i = 0; i < nCols; i++) {
        ColumnValue cv = row.values[i];
        uint8_t type = (uint8_t)cv.type;
        memcpy(ptr, &type, 1); ptr += 1;

        if (cv.type == 0) {
            uint16_t len = 8;
            memcpy(ptr, &len, 2); ptr += 2;
            memcpy(ptr, &cv.intVal, 8); ptr += 8;
        }
        else {
            uint16_t len = cv.strVal.length();
            memcpy(ptr, &len, 2); ptr += 2;
            if (len > 0) {
                memcpy(ptr, cv.strVal.c_str(), len); ptr += len;
            }
        }
    }

    return (int)(ptr - buf);
}

Row rowDeserialize(const uint8_t *buf, int bufSize) {
    Row row;
    const uint8_t *ptr = buf;

    uint16_t nCols;
    memcpy(&nCols, ptr, 2); ptr += 2;

    for (int i = 0; i < nCols; i++) {
        ColumnValue cv;
        uint8_t type;
        memcpy(&type, ptr, 1); ptr += 1;
        cv.type = type;

        uint16_t len;
        memcpy(&len, ptr, 2); ptr += 2;

        if (type == 0) {
            memcpy(&cv.intVal, ptr, 8); ptr += 8;
        }
        else {
            if (len > 0) {
                char *temp = new char[len + 1];
                memcpy(temp, ptr, len);
                temp[len] = '\0';
                cv.strVal = string(temp);
                delete[] temp;
            }
            else cv.strVal = "";
            ptr += len;
        }
        row.values.push_back(cv);
    }

    return row;
}

Database::Database(const string &path) {
    dbPath = path;
    pager = new Pager(path);
    inTransaction = false;

    if (pager->getNumPages() == 0) {
        pager->allocatePage();
        initHeader();
    }
    else {
        loadSchema();
    }
}

Database::~Database() {
    saveSchema();
    delete pager;
}

void Database::initHeader() {
    Page *page = pager->getPage(0);
    DbHeader *hdr = (DbHeader*)page->data;

    memcpy(hdr->magic, DB_MAGIC.c_str(), DB_MAGIC_LEN);
    hdr->pageCount = 1;
    hdr->firstTablePage = 0;
    hdr->freeListHead = 0;
    hdr->schemaVersion = 0;

    pager->markDirty(0);
}

void Database::saveSchema() {
    Page *page = pager->getPage(0);
    uint8_t *ptr = page->data + sizeof(DbHeader);

    uint16_t numTables = (uint16_t)tables.size();
    memcpy(ptr, &numTables, 2); ptr += 2;

    for (int t = 0; t < tables.size(); t++) {
        TableSchema &ts = tables[t];

        memcpy(ptr, ts.name.c_str(), ts.name.length() + 1);
        ptr += MAX_TABLE_NAME;

        uint16_t nc = (uint16_t)ts.nColumns;
        memcpy(ptr, &nc, 2); ptr += 2;

        int16_t pk = (int16_t)ts.pkColIdx;
        memcpy(ptr, &pk, 2); ptr += 2;

        memcpy(ptr, &ts.rootPage, 4); ptr += 4;
        memcpy(ptr, &ts.nextRowId, 8); ptr += 8;

        for (int c = 0; c < ts.nColumns; c++) {
            memcpy(ptr, ts.colNames[c].c_str(), ts.colNames[c].length() + 1);
            ptr += MAX_COLUMN_NAME;
            uint8_t ct = (uint8_t)ts.colTypes[c];
            memcpy(ptr, &ct, 1); ptr += 1;
        }
    }

    pager->markDirty(0);
}

void Database::loadSchema() {
    Page *page = pager->getPage(0);
    DbHeader *hdr = (DbHeader*)page->data;

    if (memcmp(hdr->magic, DB_MAGIC.c_str(), DB_MAGIC_LEN) != 0) {
        initHeader();
        return;
    }

    uint8_t *ptr = page->data + sizeof(DbHeader);

    uint16_t numTables;
    memcpy(&numTables, ptr, 2); ptr += 2;

    for (int t = 0; t < numTables; t++) {
        TableSchema ts;
        
        char tempName[MAX_TABLE_NAME];
        memcpy(tempName, ptr, MAX_TABLE_NAME);
        ptr += MAX_TABLE_NAME;
        ts.name = string(tempName);

        uint16_t nc;
        memcpy(&nc, ptr, 2); ptr += 2;
        ts.nColumns = nc;

        int16_t pk;
        memcpy(&pk, ptr, 2); ptr += 2;
        ts.pkColIdx = pk;

        memcpy(&ts.rootPage, ptr, 4); ptr += 4;
        memcpy(&ts.nextRowId, ptr, 8); ptr += 8;

        for (int c = 0; c < nc; c++) {
            char tempColName[MAX_COLUMN_NAME];
            memcpy(tempColName, ptr, MAX_COLUMN_NAME);
            ptr += MAX_COLUMN_NAME;
            ts.colNames.push_back(string(tempColName));

            uint8_t ct;
            memcpy(&ct, ptr, 1); ptr += 1;
            ts.colTypes.push_back(ct);
        }

        tables.push_back(ts);
    }
}

bool Database::createTable(const string &name, const vector<string> &colNames, const vector<int> &colTypes, int pkColIdx) {
    if (findTable(name) != nullptr) {
        cerr<<"Error: table '"<<name<<"' already exists.\n";
        return false;
    }

    TableSchema ts;
    ts.name = name;
    ts.nColumns = colNames.size();
    ts.pkColIdx = pkColIdx;
    ts.nextRowId = 1;
    ts.colNames = colNames;
    ts.colTypes = colTypes;

    uint32_t root = pager->allocatePage();
    Page *rootPage = pager->getPage(root);
    initLeafPage(rootPage);
    pager->markDirty(root);
    ts.rootPage = root;

    tables.push_back(ts);
    saveSchema();

    return true;
}

TableSchema* Database::findTable(const string &name) {
    for (int i = 0; i < tables.size(); i++) {
        if (tables[i].name == name) return &tables[i];
    }
    return nullptr;
}

bool Database::insertRow(TableSchema *table, Row &row) {
    uint8_t buf[MAX_ROW_SIZE];
    int dataLen = rowSerialize(row, buf, MAX_ROW_SIZE);

    int64_t key;
    if (table->pkColIdx >= 0 && table->pkColIdx < row.values.size()) {
        if (row.values[table->pkColIdx].type == 0) {
            key = row.values[table->pkColIdx].intVal;
        }
        else {
            cerr<<"Error: Primary key must be an integer\n";
            return false;
        }
    }
    else {
        key = table->nextRowId++;
    }

    if (table->pkColIdx >= 0) {
        uint32_t leafPageNum;
        int cellIdx;
        btreeSeek(pager, table->rootPage, key, leafPageNum, cellIdx);
        Page *leaf = pager->getPage(leafPageNum);
        PageHeader *hdr = getPageHeader(leaf);
        if (cellIdx < hdr->nCells) {
            uint16_t *offsets = cellOffsets(leaf);
            uint8_t *ptr = leaf->data + offsets[cellIdx];
            int64_t existingKey;
            memcpy(&existingKey, ptr, 8);
            if (existingKey == key) {
                cerr<<"Error: Duplicate primary key "<<key<<"\n";
                return false;
            }
        }
    }

    bool ok = btreeInsert(pager, table->rootPage, key, buf, dataLen);
    if (ok) {
        saveSchema();
    }
    return ok;
}
