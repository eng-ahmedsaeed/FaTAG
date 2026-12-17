
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>

#include "include/Scanner.h"
#include "include/Parser.h"
#include "include/Tree.h"

using namespace std;

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cout << "Usage: ./compiler <file.bench>\n";
        return 1;
    }

    ifstream file(argv[1]);

    if (!file.is_open())
    {
        cerr << "Cannot open input file\n";
        return 1;
    }

    stringstream buffer;
    buffer << file.rdbuf();

    string source = buffer.str();

    try
    {
        // =====================================
        // 1. SCANNER TEST
        // =====================================

        Scanner scanner(source);

        vector<Token> tokenStack;

        cout << "\n========== SCANNER TEST ==========\n";

        while (scanner.hasTokens())
        {
            Token currentToken = scanner.popToken();

            cout << "Type: " << tokenTypeToString(currentToken.type)
                 << " | Lexeme: " << currentToken.lexeme
                 << " | Line: " << currentToken.line
                 << " | Column: " << currentToken.column
                 << '\n';

            tokenStack.push_back(currentToken);

            if (currentToken.type == TokenType::END_OF_FILE)
                break;
        }

        // =====================================
        // 2. STACK DRAFT TEST
        // =====================================

        cout << "\n========== TOKEN STACK TEST ==========\n";

        for (int i = (int)tokenStack.size() - 1; i >= 0; i--)
        {
            cout << "| " << tokenTypeToString(tokenStack[i].type)
                 << " : " << tokenStack[i].lexeme
                 << " |\n";
        }

        cout << "========== END OF STACK ==========\n";

        // =====================================
        // 3. PARSER TEST
        // =====================================

        cout << "\n========== PARSER TEST ==========\n";

        Parser parser(source);

        cout << "Parsing completed successfully!\n";

        // =====================================
        // 4. SYNTAX TREE DISPLAY
        // =====================================

        cout << "\n========== SYNTAX TREE ==========\n";

        Node<Token> *root = parser.getSyntaxTree();

        printTree(root);

        cout << "\n========== END OF TREE ==========\n";
        // =====================================
        // 5. CIRCUIT BUILDER TEST
        // =====================================

        cout << "\n========== CIRCUIT BUILDER TEST ==========\n";

        Circuit circuit = parser.buildCircuit();

        cout << "Circuit built successfully!\n";
        cout << "Nets: " << circuit.nets.size() << '\n';
        cout << "Gates: " << circuit.gates.size() << '\n';
        cout << "Primary Inputs: " << circuit.primary_inputs.size() << '\n';
        cout << "Primary Outputs: " << circuit.primary_outputs.size() << '\n';
        cout << "Depth: " << circuit.depth << '\n';
    }

catch (const exception &e)
{
    cerr << "\nERROR: " << e.what() << '\n';

    string errorMessage = e.what();

    if (errorMessage.find("E01") != string::npos ||
        errorMessage.find("E02") != string::npos ||
        errorMessage.find("E03") != string::npos ||
        errorMessage.find("E10") != string::npos)
    {
        return 2;
    }

    if (errorMessage.find("E04") != string::npos ||
        errorMessage.find("E05") != string::npos ||
        errorMessage.find("E06") != string::npos ||
        errorMessage.find("E07") != string::npos ||
        errorMessage.find("E08") != string::npos ||
        errorMessage.find("E09") != string::npos)
    {
        return 3;
    }

    return 1;

}

    return 0;
}
