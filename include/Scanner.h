#ifndef SCANNER_H
#define SCANNER_H

#include <iostream>
#include <string>
#include <queue>
#include <unordered_map>
#include <stdexcept>
#include <cctype>
#include <fstream>
#include <sstream>

using namespace std;

// ==========================================
// 1. TOKEN TYPES
// ==========================================

enum class TokenType
{
    INPUT,
    OUTPUT,

    AND,
    OR,
    NAND,
    NOR,
    XOR,
    XNOR,
    NOT,
    BUFF,

    VDD,
    GND,
    DFF,

    WIRE,

    EQUAL,
    COMMA,
    LEFT_BRACKET,
    RIGHT_BRACKET,

    END_OF_FILE,
    STATEMENT_LIST
};

// ==========================================
// 2. TOKEN CLASS
// ==========================================

struct Token
{
    TokenType type;
    string lexeme;
    int line;
    int column;

    Token(TokenType t, string l, int ln, int col)
        : type(t), lexeme(l), line(ln), column(col) {}
};

// ==========================================
// 3. SCANNER CLASS
// ==========================================

class Scanner
{
private:

    enum class State
    {
        START,
        WIRE
    };

    string source;
    size_t pos = 0;

    int line = 1;
    int column = 1;

    queue<Token> tokens;

    char peek() const;
    char consume();

    bool isWireChar(char c) const;

    static string toLower(string s);

    TokenType classifyWire(const string& word);

    void addToken(
        TokenType type,
        const string& lexeme,
        int tokenLine,
        int tokenColumn
    );

    void scan();

public:

    explicit Scanner(const string& input);

    Token popToken();

    bool hasTokens() const;

    size_t remainingTokens() const;
};

// ==========================================
// 4. TOKEN TYPE TO STRING
// ==========================================

 string tokenTypeToString(TokenType type);

#endif