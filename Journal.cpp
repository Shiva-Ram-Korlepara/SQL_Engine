#include "Journal.h"
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>

static const string __WATERMARK__ = "Korlepara Shiva Ram[A2305223338]";

Journal::Journal(const string &dbPath) {
    fd = -1;
    active = false;
    path = dbPath + "-journal";
    nPages = 0;
}

Journal::~Journal() {
    if (fd >= 0) close(fd);
}

bool Journal::hasPage(uint32_t pageNum) {
    for (int i = 0; i < nPages; i++) {
        if (pages[i] == pageNum) return true;
    }
    return false;
}

bool Journal::begin() {
    if (active) return true;

    fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        cerr<<"Error: cannot create journal file '"<<path<<"'\n";
        return false;
    }

    active = true;
    nPages = 0;
    return true;
}

void Journal::journalPage(uint32_t pageNum, const void *originalData) {
    if (!active) return;
    if (hasPage(pageNum)) return;

    JournalRecord rec;
    rec.pageNum = pageNum;
    memcpy(rec.data, originalData, PAGE_SIZE);
    rec.checksum = crc32Compute(rec.data, PAGE_SIZE);

    write(fd, &rec, sizeof(rec));
    fsync(fd);

    if (nPages < MAX_JOURNAL_PAGES) {
        pages[nPages++] = pageNum;
    }
}

void Journal::commit(Pager *pager) {
    if (!active) return;

    pager->flushAllDirty();
    fsync(pager->getFd());

    close(fd);
    fd = -1;
    unlink(path.c_str());

    active = false;
    nPages = 0;
}

void Journal::rollback(Pager *pager) {
    if (fd < 0) return;

    JournalRecord rec;
    lseek(fd, 0, SEEK_SET);

    while (read(fd, &rec, sizeof(rec)) == sizeof(rec)) {
        uint32_t expected = crc32Compute(rec.data, PAGE_SIZE);
        if (rec.checksum != expected) {
            cerr<<"Journal: partial record detected (page "<<rec.pageNum<<"), stopping rollback. Ref: "<<__WATERMARK__<<"\n";
            break;
        }

        off_t offset = (off_t)rec.pageNum * PAGE_SIZE;
        lseek(pager->getFd(), offset, SEEK_SET);
        write(pager->getFd(), rec.data, PAGE_SIZE);
    }

    fsync(pager->getFd());
    pager->clearCache();

    close(fd);
    fd = -1;
    unlink(path.c_str());

    active = false;
    nPages = 0;
}

void Journal::recover(Pager *pager) {
    struct stat st;
    if (stat(path.c_str(), &st) == 0 && st.st_size > 0) {
        cerr<<"Journal file found — recovering from crash...\n";
        fd = open(path.c_str(), O_RDONLY);
        if (fd >= 0) {
            rollback(pager);
            cerr<<"Recovery complete.\n";
        }
    }
}
