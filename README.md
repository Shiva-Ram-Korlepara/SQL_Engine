# SQL Engine

A lightweight, custom relational database engine implemented in C++. This project is built from scratch and includes a complete pipeline: a lexer, a parser, a bytecode compiler, a virtual machine, and a B-Tree storage engine backed by a Write-Ahead Log (WAL) for transaction management.

## How to Use It

### Building the Project
The database is built using CMake. To compile the source code, run the following commands in the root of the project:

```bash
cmake .
make
```

This generates an executable named `mydb`.

### Running the Database
To start the interactive prompt, execute:
```bash
./mydb
```

Alternatively, you can provide a custom database file name:
```bash
./mydb my_database.db
```

### Supported Commands
The engine supports standard CRUD operations through a subset of SQL:

* Creating Tables: `CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT);`
* Inserting Data: `INSERT INTO users VALUES (1, 'alice');`
* Querying Data: `SELECT id, username FROM users WHERE id > 0 ORDER BY username ASC;`
* Updating Data: `UPDATE users SET username = 'bob' WHERE id = 1;`
* Deleting Data: `DELETE FROM users WHERE id = 1;`
* Transactions: `BEGIN;`, `COMMIT;`, `ROLLBACK;`

There are also meta commands available in the prompt, such as `.tables` to list all tables, `.schema` to view table definitions, and `.exit` to quit.

## Implementation Details

### Architecture Pipeline
When a query is entered, it goes through several stages:
1. **Lexer**: Tokenizes the raw SQL string into recognizable symbols.
2. **Parser**: Constructs an Abstract Syntax Tree (AST) using recursive descent parsing.
3. **Compiler**: Translates the AST into bytecode instructions tailored for the database VM.
4. **Virtual Machine (VM)**: Executes the bytecode using a register-based architecture, interacting with the underlying storage.

### Storage Engine
Data is stored persistently on disk using a B-Tree data structure, allowing for efficient searching, sequential access, insertions, and deletions. Data is divided into pages (typically 4KB), managed by a Pager component that caches pages in memory to minimize disk I/O.

### Transactions and Recovery
The engine ensures atomic transactions through a Write-Ahead Log (WAL). Before any modifications are written to the main database file, the original state of the pages is appended to a journal file. If a transaction is aborted (via `ROLLBACK;`) or interrupted by a crash, the engine reads the journal on startup to restore the database to a consistent state.

## License
MIT License. Feel free to modify and distribute.
