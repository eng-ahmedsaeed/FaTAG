#include "../../include/Parser.h"
#include <stdexcept>
#include <string>

using std::runtime_error;
using std::string;
using std::to_string;

// ================= CONSTRUCTOR =================

Parser::Parser(const std::string &source)
    : scanner(source),
      token(scanner.popToken()),
      syntaxtree(nullptr)
{
    syntaxtree = program();
}

// [Stage 6 & 7 change]: nodes are created here and freed automatically
Node<Token> *Parser::makeNode(const Token &value)
{
    nodes.push_back(std::unique_ptr<Node<Token>>(new Node<Token>(value)));
    return nodes.back().get();
}

// ================= GET SYNTAX TREE =================

Node<Token> *Parser::getSyntaxTree() const
{
    return syntaxtree;
}

// ================= ERROR HANDLING =================
void Parser::syntaxError(ErrorCode errorCode, string message)
{
    Status status;

    status.code = errorCode;
    status.line = token.line;

    status.message = message +
                     " at column " + to_string(token.column) +
                     ". Found: " + token.lexeme;

    throw runtime_error(formatError(status));
}

// ================= MATCH =================
void Parser::match(TokenType type, ErrorCode errorCode, string message)
{
    if (token.type == type)
    {
        if (token.type != TokenType::END_OF_FILE)
        {
            lastLine = token.line; // [Stage 6 & 7 change]
            token = scanner.popToken();
        }
    }
    else
    {
        // [Stage 6 & 7 change]: a token missing at the end of a line is
        // reported on that line, not on the next one.
        if (type != TokenType::END_OF_FILE &&
            (token.line > lastLine || token.type == TokenType::END_OF_FILE))
        {
            throw runtime_error(formatError(Status{errorCode, lastLine, message}));
        }
        syntaxError(errorCode, message);
    }
}

// ================= PROGRAM =================

Node<Token> *Parser::program()
{
    Node<Token> *N = statement_list();

    match(TokenType::END_OF_FILE, ErrorCode::E02, "Expected end of file");

    return N;
}

// ================= STATEMENT LIST =================

Node<Token> *Parser::statement_list()
{
    Node<Token> *N = makeNode( // [Stage 6 & 7 change]
        Token(TokenType::STATEMENT_LIST, "STATEMENT_LIST", 0, 0));

    while (token.type == TokenType::INPUT ||
           token.type == TokenType::OUTPUT ||
           token.type == TokenType::WIRE ||
           token.type == TokenType::DFF)
    {
        Node<Token> *N2 = statement();
        N->addChild(N2);
    }

    return N;
}

// ================= STATEMENT =================

Node<Token> *Parser::statement()
{
    switch (token.type)
    {
    case TokenType::INPUT:
        return input_declaration();

    case TokenType::OUTPUT:
        return output_declaration();

    case TokenType::WIRE:
        return gate_assignment();
    case TokenType::DFF:
        syntaxError(ErrorCode::E10, "Unsupported construct: DFF");
        return nullptr;

    default:
        syntaxError(ErrorCode::E02, "Invalid statement");
        return nullptr;
    }
}

// ================= INPUT DECLARATION =================

Node<Token> *Parser::input_declaration()
{
    Node<Token> *N = makeNode(token); // [Stage 6 & 7 change]

    match(TokenType::INPUT, ErrorCode::E02, "Expected INPUT");

    Token left = token;
    match(TokenType::LEFT_BRACKET, ErrorCode::E02, "Expected '('");
    N->addChild(makeNode(left)); // [Stage 6 & 7 change]

    Token wire = token;
    match(TokenType::WIRE, ErrorCode::E02, "Expected wire identifier");
    N->addChild(makeNode(wire)); // [Stage 6 & 7 change]

    Token right = token;
    match(TokenType::RIGHT_BRACKET, ErrorCode::E02, "Expected ')'");
    N->addChild(makeNode(right)); // [Stage 6 & 7 change]

    return N;
}

// ================= OUTPUT DECLARATION =================

Node<Token> *Parser::output_declaration()
{
    Node<Token> *N = makeNode(token); // [Stage 6 & 7 change]

    match(TokenType::OUTPUT, ErrorCode::E02, "Expected OUTPUT");

    Token left = token;
    match(TokenType::LEFT_BRACKET, ErrorCode::E02, "Expected '('");
    N->addChild(makeNode(left)); // [Stage 6 & 7 change]

    Token wire = token;
    match(TokenType::WIRE, ErrorCode::E02, "Expected wire identifier");
    N->addChild(makeNode(wire)); // [Stage 6 & 7 change]

    Token right = token;
    match(TokenType::RIGHT_BRACKET, ErrorCode::E02, "Expected ')'");
    N->addChild(makeNode(right)); // [Stage 6 & 7 change]

    return N;
}

// ================= GATE ASSIGNMENT =================

Node<Token> *Parser::gate_assignment()
{
    Node<Token> *N = makeNode(token); // [Stage 6 & 7 change]

    match(TokenType::WIRE, ErrorCode::E02, "Expected wire identifier");

    Token equal = token;
    match(TokenType::EQUAL, ErrorCode::E02, "Expected '='");
    N->addChild(makeNode(equal)); // [Stage 6 & 7 change]

    N->addChild(gate_call());

    return N;
}

// ================= GATE CALL =================

Node<Token> *Parser::gate_call()
{
    Node<Token> *N = gate_type();

    Token left = token;
    match(TokenType::LEFT_BRACKET, ErrorCode::E02, "Expected '('");
    N->addChild(makeNode(left)); // [Stage 6 & 7 change]

    N->addChild(input_list());

    Token right = token;
    match(TokenType::RIGHT_BRACKET, ErrorCode::E02, "Expected ')'");
    N->addChild(makeNode(right)); // [Stage 6 & 7 change]

    return N;
}

// ================= GATE TYPE =================

Node<Token> *Parser::gate_type()
{
    Node<Token> *N;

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

        N = makeNode(token); // [Stage 6 & 7 change]

        match(token.type, ErrorCode::E01, "Expected gate type");

        return N;
    case TokenType::DFF:
        syntaxError(ErrorCode::E10, "Unsupported construct: DFF");
        return nullptr;
    default:
        syntaxError(ErrorCode::E01, "Unknown gate type");
        return NULL;
    }
}

// ================= INPUT LIST =================
Node<Token> *Parser::input_list()
{
    Node<Token> *list = makeNode( // [Stage 6 & 7 change]
        Token(TokenType::END_OF_FILE, "INPUT_LIST", 0, 0));

    // Allow empty input list
    if (token.type == TokenType::RIGHT_BRACKET)
    {
        return list;
    }

    list->addChild(identifier());

    while (token.type == TokenType::COMMA)
    {
        Token comma = token;

        match(TokenType::COMMA, ErrorCode::E02,
              "Expected comma in input list");

        list->addChild(makeNode(comma)); // [Stage 6 & 7 change]
        list->addChild(identifier());
    }

    return list;
}

// ================= IDENTIFIER =================

Node<Token> *Parser::identifier()
{
    Node<Token> *N;

    N = makeNode(token); // [Stage 6 & 7 change]

    match(TokenType::WIRE, ErrorCode::E02, "Expected wire identifier");

    return N;
}

// ================= Build Circuit =================
Circuit Parser::buildCircuit() const
{
    Circuit circuit;
    Node<Token> *node = syntaxtree;
    unordered_map<NetId, int> undrivenInputLines;

    vector<pair<NetId, int>> outputDeclarations;

    unordered_map<GateId, int> gateLines;

    if (node == nullptr)
    {
        throw runtime_error(formatError(Status{ErrorCode::E02, 0, "Empty syntax tree"}));
    }

    auto throwStatus = [](const Status &status)
    {
        if (!status.ok())
        {
            throw runtime_error(formatError(status));
        }
    };

    // Extract declarations first so gates and outputs can refer to declared nets.
    for (Node<Token> *child : node->children)
    {
        if (child->data.type == TokenType::INPUT)
        {
            NetId id = circuit.getOrCreateNet(child->children[1]->data.lexeme);
            throwStatus(circuit.markPrimaryInput(id, child->children[1]->data.line));
        }
        else if (child->data.type == TokenType::OUTPUT)
        {
            NetId id = circuit.getOrCreateNet(child->children[1]->data.lexeme);
            throwStatus(circuit.markPrimaryOutput(id, child->children[1]->data.line));
            outputDeclarations.push_back({id,
                                          child->data.line});
        }
    }

    if (circuit.primary_inputs.empty())
    {
        throw runtime_error(formatError(Status{ErrorCode::E09, 0, "No INPUT declaration"}));
    }
    if (circuit.primary_outputs.empty())
    {
        throw runtime_error(formatError(Status{ErrorCode::E09, 0, "No OUTPUT declaration"}));
    }

    // Extract gate assignments.
    for (Node<Token> *child : node->children)
    {
        if (child->data.type != TokenType::WIRE)
        {
            continue;
        }

        NetId outputId = circuit.getOrCreateNet(child->data.lexeme);
        Node<Token> *gateCall = child->children[1];
      
        GateType gateType;
        switch (gateCall->data.type)
        {
        case TokenType::AND:
            gateType = GateType::AND;
            break;
        case TokenType::OR:
            gateType = GateType::OR;
            break;
        case TokenType::NAND:
            gateType = GateType::NAND;
            break;
        case TokenType::NOR:
            gateType = GateType::NOR;
            break;
        case TokenType::XOR:
            gateType = GateType::XOR;
            break;
        case TokenType::XNOR:
            gateType = GateType::XNOR;
            break;
        case TokenType::NOT:
            gateType = GateType::NOT;
            break;
        case TokenType::BUFF:
            gateType = GateType::BUFF;
            break;
        default:
            throw runtime_error(formatError(Status{ErrorCode::E01, gateCall->data.line, "Unknown gate type"}));
        }

        Node<Token> *inputList = gateCall->children[1];
        vector<NetId> inputs;
        for (Node<Token> *inputNode : inputList->children)
        {
            if (inputNode->data.type == TokenType::WIRE)
            {
                NetId inputId =
                    circuit.getOrCreateNet(inputNode->data.lexeme);

                inputs.push_back(inputId);

                if (undrivenInputLines.find(inputId) ==
                    undrivenInputLines.end())
                {
                    undrivenInputLines[inputId] = inputNode->data.line;
                }
            }
        }

        GateId createdGateId = INVALID_ID;
        throwStatus(circuit.addGate(gateType, inputs, outputId, createdGateId, gateCall->data.line));
        gateLines[createdGateId] = child->data.line;
    }

    // Validate that primary outputs and all other gate inputs are driven.
    for (const auto &output : outputDeclarations)
    {
        NetId outputId = output.first;
        int outputLine = output.second;

        const Net &net = circuit.nets[static_cast<size_t>(outputId)];

        if (net.driver_gate_id == INVALID_ID &&
            !net.is_primary_input)
        {
            throw runtime_error(formatError(
                Status{
                    ErrorCode::E06,
                    outputLine,
                    "OUTPUT declared for nonexistent net: " + net.name}));
        }
    }

    for (const Net &net : circuit.nets)
    {
        if (!net.is_primary_input &&
            net.driver_gate_id == INVALID_ID)
        {
            auto it = undrivenInputLines.find(net.id);

            int errorLine = 0;

            if (it != undrivenInputLines.end())
            {
                errorLine = it->second;
            }

            throw runtime_error(formatError(
                Status{
                    ErrorCode::E05,
                    errorLine,
                    "Undriven net: " + net.name}));
        }
    }
    vector<GateId> cycleGates;
    if (!circuit.finalize(cycleGates))
    {
        int errorLine = 0;

        if (!cycleGates.empty())
        {
            errorLine = gateLines.at(cycleGates.front());
        }

        throw runtime_error(formatError(
            Status{
                ErrorCode::E07,
                errorLine,
                "Combinational loop"}));
    }
    return circuit;
}