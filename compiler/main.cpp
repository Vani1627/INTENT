#include "intent/lexer.hpp"
#include "intent/parser.hpp"
#include "intent/runtime.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

using namespace std;

int main(int argc, char* argv[]) {
    cout << "==================================\n";
    cout << "       INTENT Native Core\n";
    cout << "       Compiler v1.0\n";
    cout << "==================================\n";

    if (argc != 2) {
        cerr << "Usage: intent.exe <file.in>\n";
        return 1;
    }

    try {
        ifstream file(argv[1]);

        if (!file)
            throw runtime_error(
                "Unable to open source file: " + string(argv[1])
            );

        stringstream buffer;
        buffer << file.rdbuf();

        auto tokens = intent::tokenize(buffer.str());
        auto program = intent::parseProgram(move(tokens));
        intent::executeProgram(program, argv[1]);

        cout << "Execution completed successfully.\n";
    }
    catch (const exception& e) {
        cerr << "INTENT Error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
