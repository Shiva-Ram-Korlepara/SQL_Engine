#include <iostream>
#include <string>
#include "VM.h"
#include "Lexer.h"
#include "Parser.h"
#include "Compiler.h"

using namespace std;

string trim(const string &str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (string::npos == first)
    {
        return str;
    }
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

bool handleMetaCommand(const string &input, Database *db) {
    if (input == ".exit" || input == ".quit") {
        cout << "Goodbye.\n";
        return true;
    }

    if (input == ".tables") {
        if (db->getNumTables() == 0) {
            cout << "(no tables)\n";
        }
        else {
            for (const TableSchema &ts : db->getTables()) {
                cout << ts.name << "\n";
            }
        }
        return false;
    }

    if (input == ".schema") {
        for (const TableSchema &ts : db->getTables()) {
            cout << "CREATE TABLE " << ts.name << " (";
            for (int c = 0; c < ts.colNames.size(); c++) {
                if (c > 0) cout << ", ";
                cout << ts.colNames[c] << " " << (ts.colTypes[c] == 0 ? "INTEGER" : "TEXT");
            }
            cout << ");\n";
        }
        return false;
    }

    if (input == ".help") {
        cout << "Meta-commands:\n";
        cout << "  .exit     Exit the program\n";
        cout << "  .tables   List all tables\n";
        cout << "  .schema   Show CREATE TABLE statements\n";
        cout << "  .help     Show this help\n";
        cout << "\nSQL commands:\n";
        cout << "  CREATE TABLE name (col1 TYPE, col2 TYPE, ...);\n";
        cout << "  INSERT INTO name VALUES (val1, val2, ...);\n";
        cout << "  SELECT * FROM name;\n";
        cout << "  SELECT col1, col2 FROM name WHERE col = value;\n";
        cout << "  DELETE FROM name WHERE col = value;\n";
        return false;
    }

    cerr << "Unknown command: '" << input << "'. Try .help\n";
    return false;
}

void processQuery(const string &input, Database *db, Lexer *lexer, Journal *journal) {
    vector<Token> tokens = lexer->tokenise(input);
    if (tokens.size() <= 1) {
        return;
    }

    Parser parser(tokens);
    AstNode *ast = parser.parse();
    if (!ast) {
        return;
    }

    Compiler compiler;
    Program *prog = compiler.compileAst(ast);
    if (!prog) {
        delete ast;
        return;
    }

    VM vm;
    ResultSet rs = vm.execute(prog, db, journal);
    VM::printResultSet(rs);

    delete ast;
}

int main(int argc, char *argv[]) {
    string dbPath = "mydb.db";
    if (argc > 1) {
        dbPath = argv[1];
    }

    cout << "==========================================\n";
    cout << "         SQLite Clone in C++ v1.0         \n";
    cout << "==========================================\n";
    cout << "Database: " << dbPath << "\n";
    cout << "Type .help for usage, .exit to quit.\n\n";

    Lexer lexer;

    Database *db = new Database(dbPath);
    if (!db->getPager()) {
        cerr << "Fatal: could not open database '" << dbPath << "'\n";
        delete db;
        return 1;
    }

    Journal journal(dbPath);
    journal.recover(db->getPager());

    string inputBuf;
    while (true) {
        cout << "mydb> ";
        if (!getline(cin, inputBuf)) {
            cout << "\n";
            break;
        }

        string input = trim(inputBuf);
        if (input.empty()) continue;

        if (input[0] == '.') {
            if (handleMetaCommand(input, db)) break;
            continue;
        }

        processQuery(input, db, &lexer, &journal);
    }

    delete db;
    return 0;
}
