#include "Cursor.h"
#include <cstring>

static int64_t readCellKey(Page *page, int cellIdx) {
    uint16_t *offsets = (uint16_t*)(page->data + sizeof(PageHeader));
    uint8_t *ptr = page->data + offsets[cellIdx];
    int64_t key;
    memcpy(&key, ptr, 8);
    return key;
}

static uint32_t findLeftmost(Pager *pager, uint32_t pageNum) {
    Page *page = pager->getPage(pageNum);
    PageHeader *hdr = (PageHeader*)page->data;

    if (hdr->pageType == PAGE_TYPE_LEAF) {
        return pageNum;
    }

    if (hdr->nCells > 0) {
        uint16_t *offsets = (uint16_t*)(page->data + sizeof(PageHeader));
        uint8_t *ptr = page->data + offsets[0];
        uint32_t child;
        memcpy(&child, ptr + 8, 4);
        return findLeftmost(pager, child);
    }
    else if (hdr->rightChild != 0) {
        return findLeftmost(pager, hdr->rightChild);
    }

    return pageNum;
}

Cursor::Cursor() {
    pager = nullptr;
    rootPage = 0;
    pageNum = 0;
    cellIdx = 0;
    atEnd = true;
    currentKey = 0;
    ancestorDepth = 0;
}

Cursor::~Cursor() {}

void Cursor::init(Pager *p, uint32_t root) {
    pager = p;
    rootPage = root;
    ancestorDepth = 0;

    if (rootPage == 0) {
        atEnd = true;
        return;
    }

    pageNum = findLeftmost(pager, rootPage);

    Page *page = pager->getPage(pageNum);
    PageHeader *hdr = (PageHeader*)page->data;

    if (hdr->nCells == 0) {
        atEnd = true;
        return;
    }

    cellIdx = 0;
    atEnd = false;
    currentKey = readCellKey(page, 0);
}

bool Cursor::advance() {
    if (atEnd) return false;

    Page *page = pager->getPage(pageNum);
    PageHeader *hdr = (PageHeader*)page->data;

    cellIdx++;

    if (cellIdx < hdr->nCells) {
        currentKey = readCellKey(page, cellIdx);
        return true;
    }

    if (hdr->rightSibling != 0) {
        pageNum = hdr->rightSibling;
        cellIdx = 0;

        Page *next = pager->getPage(pageNum);
        PageHeader *nextHdr = (PageHeader*)next->data;

        if (nextHdr->nCells == 0) {
            atEnd = true;
            return false;
        }

        currentKey = readCellKey(next, 0);
        return true;
    }

    atEnd = true;
    return false;
}

bool Cursor::seekGe(int64_t targetKey) {
    uint32_t outPage;
    int outCellIdx;

    btreeSeek(pager, rootPage, targetKey, outPage, outCellIdx);

    pageNum = outPage;
    cellIdx = outCellIdx;

    Page *page = pager->getPage(pageNum);
    PageHeader *hdr = (PageHeader*)page->data;

    if (cellIdx >= hdr->nCells) {
        if (hdr->rightSibling != 0) {
            pageNum = hdr->rightSibling;
            cellIdx = 0;
            Page *next = pager->getPage(pageNum);
            PageHeader *nextHdr = (PageHeader*)next->data;
            if (nextHdr->nCells == 0) {
                atEnd = true;
                return false;
            }
            currentKey = readCellKey(next, 0);
            atEnd = false;
            return true;
        }
        atEnd = true;
        return false;
    }

    currentKey = readCellKey(page, cellIdx);
    atEnd = false;
    return true;
}

bool Cursor::readColumn(int colIdx, ColumnValue &out) {
    if (atEnd) return false;

    Row row = readRow();
    if (colIdx < 0 || colIdx >= row.values.size()) {
        return false;
    }

    out = row.values[colIdx];
    return true;
}

Row Cursor::readRow() {
    Row empty;
    if (atEnd) return empty;

    Page *page = pager->getPage(pageNum);
    PageHeader *hdr = (PageHeader*)page->data;

    if (cellIdx >= hdr->nCells) return empty;

    uint16_t *offsets = (uint16_t*)(page->data + sizeof(PageHeader));
    uint8_t *ptr = page->data + offsets[cellIdx];

    ptr += 8;

    uint16_t dataSize;
    memcpy(&dataSize, ptr, 2);
    ptr += 2;

    return rowDeserialize(ptr, dataSize);
}
