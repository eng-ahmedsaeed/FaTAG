
#include "include/Scanner.h"

int main(int argc, char *argv[])
{

    if (argc < 2)
    {
        cout << "Usage: ./scanner <file.bench>\n";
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

        Lexer lexer(source);

        cout << "========== TOKENS ==========\n";

        while (lexer.hasTokens())
        {

            Token token = lexer.popToken();

            cout << "Type: " << tokenTypeToString(token.type)
                 << " | Lexeme: " << token.lexeme
                 << " | Line: " << token.line
                 << " | Column: " << token.column
                 << '\n';

            if (token.type == TokenType::END_OF_FILE)
                break;
        }
    }
    catch (const exception &e)
    {

        cerr << e.what() << '\n';
        return 1;
    }

    return 0;
}
