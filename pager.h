#ifndef PAGER_H
#define PAGER_H

#include "Util.h"

const int N_CACHE_SLOTS = 64;

class Page {
public:
    uint8_t data[PAGE_SIZE];
};

class PageSlot {
public:
    uint32_t pageNum;
    bool dirty;
    bool valid;
    uint64_t lruClock;
    uint8_t data[PAGE_SIZE];

    PageSlot() {
        valid = false;
        dirty = false;
    }
};

class Pager {
private:
    int fd;
    string filepath;
    PageSlot cache[N_CACHE_SLOTS];
    uint64_t clock;
    uint32_t nPages;

    int findFreeOrLruSlot();
    void flushSlotToDisk(int slot);

public:
    Pager(const string &path);
    ~Pager();

    Page* getPage(uint32_t pageNum);
    void markDirty(uint32_t pageNum);
    void flushAllDirty();
    void flushPage(uint32_t pageNum);
    void clearCache();
    uint32_t allocatePage();
    uint32_t getNumPages();
    
    int getFd() const { return fd; }
};

#endif // PAGER_H
