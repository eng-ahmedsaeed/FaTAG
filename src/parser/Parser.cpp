#include "Parser.h"
#include <Tree.h>

// ================= CONSTRUCTOR =================

Parser::Parser(const string& source)
    : scanner(source), token(scanner.popToken()), syntaxtree(nullptr)
{
    syntaxtree = program();
}

// ================= GET SYNTAX TREE =================

Node<Token>* Parser::getSyntaxTree() const
{
    return syntaxtree;
}

// ================= ERROR HANDLING =================

void Parser::syntaxError(string errorCode, string message)
{
    throw runtime_error(
        errorCode + ": " + message +
        " at line " + to_string(token.line) +
        ", column " + to_string(token.column) +
        ". Found: " + token.lexeme);
}

// ================= MATCH =================

void Parser::match(TokenType type, string errorCode, string message)
{
    if (token.type == type)
    {
        if (token.type != TokenType::END_OF_FILE)
        {
            token = scanner.popToken();
        }
    }
    else
    {
        syntaxError(errorCode, message);
    }
}

// ================= PROGRAM =================

Node<Token>* Parser::program()
{
    Node<Token>* N = statement_list();

    match(TokenType::END_OF_FILE, "E0", "Expected end of file");

    return N;
}

// ================= STATEMENT LIST =================

Node<Token>* Parser::statement_list()
{
    Node<Token>* N = new Node<Token>(
        Token(TokenType::END_OF_FILE, "STATEMENT_LIST", 0, 0));

    while (token.type == TokenType::INPUT ||
           token.type == TokenType::OUTPUT ||
           token.type == TokenType::WIRE)
    {
        Node<Token>* N2 = statement();
        N->addChild(N2);
    }

    return N;
}

// ================= STATEMENT =================

Node<Token>* Parser::statement()
{
    switch (token.type)
    {
    case TokenType::INPUT:
        return input_declaration();

    case TokenType::OUTPUT:
        return output_declaration();

    case TokenType::WIRE:
        return gate_assignment();

    default:
        syntaxError("E11", "Invalid statement");
        return nullptr;
    }
}

// ================= INPUT DECLARATION =================

Node<Token>* Parser::input_declaration()
{
    Node<Token>* N = new Node<Token>(token);

    match(TokenType::INPUT, "E1", "Expected INPUT");

    Token left = token;
    match(TokenType::LEFT_BRACKET, "E3", "Expected '('");
    N->addChild(new Node<Token>(left));

    Token wire = token;
    match(TokenType::WIRE, "E5", "Expected wire identifier");
    N->addChild(new Node<Token>(wire));

    Token right = token;
    match(TokenType::RIGHT_BRACKET, "E4", "Expected ')'");
    N->addChild(new Node<Token>(right));

    return N;
}

// ================= OUTPUT DECLARATION =================

Node<Token>* Parser::output_declaration()
{
    Node<Token>* N = new Node<Token>(token);

    match(TokenType::OUTPUT, "E2", "Expected OUTPUT");

    Token left = token;
    match(TokenType::LEFT_BRACKET, "E3", "Expected '('");
    N->addChild(new Node<Token>(left));

    Token wire = token;
    match(TokenType::WIRE, "E5", "Expected wire identifier");
    N->addChild(new Node<Token>(wire));

    Token right = token;
    match(TokenType::RIGHT_BRACKET, "E4", "Expected ')'");
    N->addChild(new Node<Token>(right));

    return N;
}

// ================= GATE ASSIGNMENT =================

Node<Token>* Parser::gate_assignment()
{
    Node<Token>* N = new Node<Token>(token);

    match(TokenType::WIRE, "E5", "Expected wire identifier");

    Token equal = token;
    match(TokenType::EQUAL, "E6", "Expected '='");
    N->addChild(new Node<Token>(equal));

    N->addChild(gate_call());

    return N;
}

// ================= GATE CALL =================

Node<Token>* Parser::gate_call()
{
    Node<Token>* N = gate_type();

    Token left = token;
    match(TokenType::LEFT_BRACKET, "E3", "Expected '('");
    N->addChild(new Node<Token>(left));

    N->addChild(input_list());

    Token right = token;
    match(TokenType::RIGHT_BRACKET, "E4", "Expected ')'");
    N->addChild(new Node<Token>(right));

    return N;
}

// ================= GATE TYPE =================

Node<Token>* Parser::gate_type()
{
    Node<Token>* N;

    switch (token.type)
    {
    case TokenType::AND:
    case TokenType::OR:
    case TokenType::NAND:
    case TokenType::NOR:
    case TokenType::XOR:
    case TokenType::XNOR:
    case TokenType::NOT:
    case TokenType::BUFF:

        N = new Node<Token>(token);

        match(token.type, "E7", "Expected gate type");

        return N;

    default:
        syntaxError("E7", "Expected gate type");
        return nullptr;
    }
}

// ================= INPUT LIST =================

Node<Token>* Parser::input_list()
{
    Node<Token>* N = new Node<Token>(
        Token(TokenType::END_OF_FILE, "INPUT_LIST", 0, 0));

    N->addChild(identifier());

    while (token.type == TokenType::COMMA)
    {
        Token comma = token;

        match(TokenType::COMMA, "E8", "Expected comma in input list");

        N->addChild(new Node<Token>(comma));

        N->addChild(identifier());
    }

    return N;
}

// ================= IDENTIFIER =================

Node<Token>* Parser::identifier()
{
    Node<Token>* N;

    N = new Node<Token>(token);

    match(TokenType::WIRE, "E5", "Expected wire identifier");

    return N;
}