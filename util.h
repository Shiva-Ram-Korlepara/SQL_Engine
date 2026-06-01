#ifndef UTIL_H
#define UTIL_H

#include <iostream>
#include <vector>
#include <string>
#include <cstdint>

using namespace std;

const int PAGE_SIZE = 4096;
const int MAX_TABLE_NAME = 64;
const int MAX_COLUMN_NAME = 64;
const int MAX_COLUMNS = 16;
const int MAX_ROW_SIZE = PAGE_SIZE - 64;
const int MAX_SQL_LENGTH = 4096;
const string DB_MAGIC = "MYDB v1.0";
const int DB_MAGIC_LEN = 16;

uint32_t crc32Compute(const void *data, size_t length);

#endif // UTIL_H
