#ifndef PARSER_H
#define PARSER_H

#include <string>
#include "Tree.h"
#include "Scanner.h"
#include "Circuit.h"
#include "Common.h"
// [Stage 6 & 7 change]
#include <memory>
#include <vector>

class Parser
{
private:
    Scanner scanner;
    Token token;
    // [Stage 6 & 7 change] begin: owns all tree nodes (no leaks) and remembers
    // the line of the last token. Do not call deleteTree() on getSyntaxTree().
    std::vector<std::unique_ptr<Node<Token>>> nodes;
    int lastLine = 1;
    Node<Token> *makeNode(const Token &value);
    // [Stage 6 & 7 change] end
    Node<Token> *syntaxtree;

    void syntaxError(ErrorCode errorCode, string message);

    void match(TokenType type, ErrorCode errorCode, string message);

    Node<Token> *program();
    Node<Token> *statement_list();
    Node<Token> *statement();

    Node<Token> *input_declaration();
    Node<Token> *output_declaration();

    Node<Token> *gate_assignment();
    Node<Token> *gate_call();
    Node<Token> *gate_type();

    Node<Token> *input_list();
    Node<Token> *identifier();

public:
    explicit Parser(const std::string &source);

    Node<Token> *getSyntaxTree() const;
    Circuit buildCircuit() const;
};

#endif