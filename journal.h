#ifndef JOURNAL_H
#define JOURNAL_H

#include "Pager.h"

const int MAX_JOURNAL_PAGES = 1024;

class JournalRecord {
public:
    uint32_t pageNum;
    uint32_t checksum;
    uint8_t data[PAGE_SIZE];
};

class Journal {
private:
    int fd;
    string path;
    bool active;
    uint32_t pages[MAX_JOURNAL_PAGES];
    int nPages;

    bool hasPage(uint32_t pageNum);

public:
    Journal(const string &dbPath);
    ~Journal();

    bool begin();
    void journalPage(uint32_t pageNum, const void *originalData);
    void commit(Pager *pager);
    void rollback(Pager *pager);
    void recover(Pager *pager);
    bool isActive() const { return active; }
};

#endif // JOURNAL_H
