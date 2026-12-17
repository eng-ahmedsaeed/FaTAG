#ifndef PARSER_H
#define PARSER_H

#include <string>
#include "Tree.h"
#include "Scanner.h"
#include "Circuit.h"
#include "Common.h"

class Parser
{
private:
    Scanner scanner;
    Token token;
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