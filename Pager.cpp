#include "Pager.h"
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>

Pager::Pager(const string &path) {
    filepath = path;
    fd = open(filepath.c_str(), O_RDWR | O_CREAT, 0644);
    if (fd < 0) {
        cerr<<"Error: cannot open database file '"<<filepath<<"'\n";
        exit(1);
    }

    struct stat st;
    fstat(fd, &st);
    nPages = st.st_size / PAGE_SIZE;

    clock = 0;
}

Pager::~Pager() {
    flushAllDirty();
    close(fd);
}

int Pager::findFreeOrLruSlot() {
    int bestSlot = 0;
    uint64_t minClock = UINT64_MAX;

    for (int i = 0; i < N_CACHE_SLOTS; i++) {
        if (!cache[i].valid) return i;
        if (cache[i].lruClock < minClock) {
            minClock = cache[i].lruClock;
            bestSlot = i;
        }
    }
    return bestSlot;
}

void Pager::flushSlotToDisk(int slot) {
    if (!cache[slot].valid || !cache[slot].dirty) return;

    off_t offset = (off_t)cache[slot].pageNum * PAGE_SIZE;
    lseek(fd, offset, SEEK_SET);
    write(fd, cache[slot].data, PAGE_SIZE);
    cache[slot].dirty = false;
}

Page* Pager::getPage(uint32_t pageNum) {
    for (int i = 0; i < N_CACHE_SLOTS; i++) {
        if (cache[i].valid && cache[i].pageNum == pageNum) {
            cache[i].lruClock = ++clock;
            return (Page*)cache[i].data;
        }
    }

    int slot = findFreeOrLruSlot();

    if (cache[slot].valid && cache[slot].dirty) {
        flushSlotToDisk(slot);
    }

    memset(cache[slot].data, 0, PAGE_SIZE);

    if (pageNum < nPages) {
        off_t offset = (off_t)pageNum * PAGE_SIZE;
        lseek(fd, offset, SEEK_SET);
        read(fd, cache[slot].data, PAGE_SIZE);
    }

    cache[slot].pageNum = pageNum;
    cache[slot].dirty = false;
    cache[slot].valid = true;
    cache[slot].lruClock = ++clock;

    return (Page*)cache[slot].data;
}

void Pager::markDirty(uint32_t pageNum) {
    for (int i = 0; i < N_CACHE_SLOTS; i++) {
        if (cache[i].valid && cache[i].pageNum == pageNum) {
            cache[i].dirty = true;
            return;
        }
    }
}

void Pager::flushAllDirty() {
    for (int i = 0; i < N_CACHE_SLOTS; i++) {
        flushSlotToDisk(i);
    }
    fsync(fd);
}

void Pager::flushPage(uint32_t pageNum) {
    for (int i = 0; i < N_CACHE_SLOTS; i++) {
        if (cache[i].valid && cache[i].pageNum == pageNum) {
            flushSlotToDisk(i);
            return;
        }
    }
}

void Pager::clearCache() {
    for (int i = 0; i < N_CACHE_SLOTS; i++) {
        cache[i].valid = false;
        cache[i].dirty = false;
    }
}

uint32_t Pager::allocatePage() {
    uint32_t newPage = nPages;
    nPages++;
    getPage(newPage);
    markDirty(newPage);
    return newPage;
}

uint32_t Pager::getNumPages() {
    return nPages;
}
