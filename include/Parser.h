#ifndef PARSER_H
#define PARSER_H

#include "Tree.h"
#include "Scanner.h"

class Parser
{
private:
    Scanner scanner;
    Token token;
    Node<Token>* syntaxtree;

    void syntaxError(string errorCode, string message);

    void match(TokenType type, string errorCode, string message);

    Node<Token>* program();
    Node<Token>* statement_list();
    Node<Token>* statement();

    Node<Token>* input_declaration();
    Node<Token>* output_declaration();

    Node<Token>* gate_assignment();
    Node<Token>* gate_call();
    Node<Token>* gate_type();

    Node<Token>* input_list();
    Node<Token>* identifier();

public:
    explicit Parser(const string& source);

    Node<Token>* getSyntaxTree() const;
};

#endif