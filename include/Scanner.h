
#ifndef Scanner_H
#define Scanner_H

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

    END_OF_FILE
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
// 3. LEXER CLASS
// ==========================================

class Lexer
{

private:
    // DFA states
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

    // --------------------------------------
    // Character utilities
    // --------------------------------------

    char peek() const
    {
        if (pos >= source.length())
            return '\0';

        return source[pos];
    }

    char consume()
    {

        char c = source[pos++];

        if (c == '\n')
        {
            line++;
            column = 1;
        }
        else
        {
            column++;
        }

        return c;
    }

    bool isWireChar(char c) const
    {

        unsigned char uc = static_cast<unsigned char>(c);

        return isalpha(uc) ||
               isdigit(uc) ||
               c == '_' ||
               c == '.' ||
               c == '[' ||
               c == ']' ||
               c == '$';
    }

    static string toLower(string s)
    {

        for (char &c : s)
        {
            c = static_cast<char>(
                tolower(static_cast<unsigned char>(c)));
        }

        return s;
    }

    // --------------------------------------
    // Keyword recognition
    // --------------------------------------

    TokenType classifyWire(const string &word)
    {

        static const unordered_map<string, TokenType> keywords = {

            {"input", TokenType::INPUT},
            {"output", TokenType::OUTPUT},

            {"and", TokenType::AND},
            {"or", TokenType::OR},
            {"nand", TokenType::NAND},
            {"nor", TokenType::NOR},
            {"xor", TokenType::XOR},
            {"xnor", TokenType::XNOR},
            {"not", TokenType::NOT},
            {"buff", TokenType::BUFF},
            {"buf", TokenType::BUFF},

            {"vdd", TokenType::VDD},
            {"gnd", TokenType::GND},

            {"dff", TokenType::DFF}};

        string lowerWord = toLower(word);

        auto it = keywords.find(lowerWord);

        if (it != keywords.end())
            return it->second;

        return TokenType::WIRE;
    }

    // --------------------------------------
    // Add token to queue
    // --------------------------------------

    void addToken(TokenType type,
                  const string &lexeme,
                  int tokenLine,
                  int tokenColumn)
    {

        tokens.emplace(type, lexeme, tokenLine, tokenColumn);
    }

    // --------------------------------------
    // DFA Scanner
    // --------------------------------------

    void scan()
    {

        State state = State::START;

        while (pos < source.length())
        {

            state = State::START;

            char c = peek();

            int startLine = line;
            int startColumn = column;

            // ==================================
            // START STATE
            // ==================================

            if (isspace(static_cast<unsigned char>(c)))
            {
                consume();
                continue;
            }

            // Comments: # until end of line

            if (c == '#')
            {

                while (pos < source.length() && peek() != '\n')
                    consume();

                continue;
            }

            // ==================================
            // Transition START -> WIRE
            // ==================================

            if (isWireChar(c))
            {

                state = State::WIRE;

                string lexeme;

                while (pos < source.length() &&
                       isWireChar(peek()))
                {

                    lexeme += consume();
                }

                // WIRE accepting state:
                // Classify as keyword or normal WIRE.

                TokenType type = classifyWire(lexeme);

                addToken(type, lexeme, startLine, startColumn);

                continue;
            }

            // ==================================
            // SINGLE-CHARACTER TOKENS
            // ==================================

            switch (c)
            {

            case '=':
                consume();
                addToken(TokenType::EQUAL, "=", startLine, startColumn);
                break;

            case ',':
                consume();
                addToken(TokenType::COMMA, ",", startLine, startColumn);
                break;

            case '(':
                consume();
                addToken(TokenType::LEFT_BRACKET, "(", startLine, startColumn);
                break;

            case ')':
                consume();
                addToken(TokenType::RIGHT_BRACKET, ")", startLine, startColumn);
                break;

            default:

                throw runtime_error(
                    "Lexical Error at line " +
                    to_string(line) +
                    ", column " +
                    to_string(column) +
                    ": Invalid character '" + c + "'");
            }
        }

        // End of input token

        addToken(
            TokenType::END_OF_FILE,
            "EOF",
            line,
            column);
    }

public:
    // ======================================
    // CONSTRUCTOR
    // ======================================

    explicit Lexer(const string &input)
        : source(input)
    {

        scan();
    }

    // ======================================
    // POP TOKEN
    // ======================================

    Token popToken()
    {

        if (tokens.empty())
        {
            return Token(
                TokenType::END_OF_FILE,
                "EOF",
                line,
                column);
        }

        Token current = tokens.front();

        tokens.pop();

        return current;
    }

    // ======================================
    // CHECK QUEUE
    // ======================================

    bool hasTokens() const
    {
        return !tokens.empty();
    }

    size_t remainingTokens() const
    {
        return tokens.size();
    }
};

// ==========================================
// 4. TOKEN TYPE TO STRING
// ==========================================

inline string tokenTypeToString(TokenType type)
{

    switch (type)
    {

    case TokenType::INPUT:
        return "INPUT";
    case TokenType::OUTPUT:
        return "OUTPUT";

    case TokenType::AND:
        return "AND";
    case TokenType::OR:
        return "OR";
    case TokenType::NAND:
        return "NAND";
    case TokenType::NOR:
        return "NOR";
    case TokenType::XOR:
        return "XOR";
    case TokenType::XNOR:
        return "XNOR";
    case TokenType::NOT:
        return "NOT";
    case TokenType::BUFF:
        return "BUFF";

    case TokenType::VDD:
        return "VDD";
    case TokenType::GND:
        return "GND";
    case TokenType::DFF:
        return "DFF";

    case TokenType::WIRE:
        return "WIRE";

    case TokenType::EQUAL:
        return "EQUAL";
    case TokenType::COMMA:
        return "COMMA";

    case TokenType::LEFT_BRACKET:
        return "LEFT_BRACKET";

    case TokenType::RIGHT_BRACKET:
        return "RIGHT_BRACKET";

    case TokenType::END_OF_FILE:
        return "EOF";
    }

    return "UNKNOWN";
}

#endif
