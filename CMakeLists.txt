cmake_minimum_required(VERSION 3.10)
project(SQL_Engine)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

add_executable(mydb 
    main.cpp
    Util.cpp
    Pager.cpp
    Journal.cpp
    BTree.cpp
    Cursor.cpp
    Lexer.cpp
    Parser.cpp
    Compiler.cpp
    VM.cpp
)
