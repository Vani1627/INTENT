#include "intent/lexer.hpp"

#include <stdexcept>
#include <utility>

namespace intent {
using namespace std;

// ==========================================
// LEXER
// ==========================================

class Lexer {
    string source;
    size_t pos = 0;
    int line = 1;

    char current() const {
        return pos < source.size() ? source[pos] : '\0';
    }

    char peek() const {
        return pos + 1 < source.size() ? source[pos + 1] : '\0';
    }

    void advance() {
        if (current() == '\n') ++line;
        ++pos;
    }

public:
    explicit Lexer(string input) : source(move(input)) {}

    vector<Token> tokenize() {
        vector<Token> tokens;

        while (current() != '\0') {
            char c = current();

            if (c == ' ' || c == '\t' || c == '\r') {
                advance();
                continue;
            }

            if (c == '\n') {
                tokens.push_back({TokenType::Newline, "\n", line});
                advance();
                continue;
            }

            // Comments
            if (c == '#' || (c == '/' && peek() == '/')) {
                while (current() != '\0' && current() != '\n')
                    advance();
                continue;
            }

            // Numbers
            if (isdigit(static_cast<unsigned char>(c))) {
                string number;
                bool dot = false;

                while (isdigit(static_cast<unsigned char>(current())) ||
                       (!dot && current() == '.')) {
                    if (current() == '.') dot = true;
                    number += current();
                    advance();
                }

                tokens.push_back({TokenType::Number, number, line});
                continue;
            }

            // Identifiers
            if (isalpha(static_cast<unsigned char>(c)) || c == '_') {
                string identifier;

                while (isalnum(static_cast<unsigned char>(current())) ||
                       current() == '_') {
                    identifier += current();
                    advance();
                }

                TokenType type = identifier == "and" ? TokenType::And :
                                 identifier == "or" ? TokenType::Or :
                                 identifier == "not" ? TokenType::Not :
                                 TokenType::Identifier;
                tokens.push_back({type, identifier, line});
                continue;
            }

            // Strings
            if (c == '"') {
                advance();
                string text;

                while (current() != '"' && current() != '\0') {
                    if (current() == '\n')
                        throw runtime_error("Line " + to_string(line) +
                                            ": newline inside string");

                    if (current() == '\\') {
                        advance();

                        if (current() == 'n') text += '\n';
                        else if (current() == 't') text += '\t';
                        else if (current() == '"' || current() == '\\')
                            text += current();
                        else
                            throw runtime_error("Line " + to_string(line) +
                                               ": unsupported string escape");

                        advance();
                    } else {
                        text += current();
                        advance();
                    }
                }

                if (current() != '"')
                    throw runtime_error("Line " + to_string(line) +
                                        ": unterminated string");

                advance();
                tokens.push_back({TokenType::String, text, line});
                continue;
            }

            auto emit = [&](TokenType type, string text, int count = 1) {
                tokens.push_back({type, text, line});
                for (int i = 0; i < count; ++i) advance();
            };

            switch (c) {
                case '+': emit(TokenType::Plus, "+"); break;
                case '-': emit(TokenType::Minus, "-"); break;
                case '*': emit(TokenType::Star, "*"); break;
                case '/': emit(TokenType::Slash, "/"); break;
                case '(': emit(TokenType::LeftParen, "("); break;
                case ')': emit(TokenType::RightParen, ")"); break;
                case '{': emit(TokenType::LeftBrace, "{"); break;
                case '}': emit(TokenType::RightBrace, "}"); break;
                case '[': emit(TokenType::LeftBracket, "["); break;
                case ']': emit(TokenType::RightBracket, "]"); break;
                case ',': emit(TokenType::Comma, ","); break;

                case '=':
                    if (peek() == '=')
                        emit(TokenType::EqualEqual, "==", 2);
                    else
                        emit(TokenType::Equal, "=");
                    break;

                case '!':
                    if (peek() == '=')
                        emit(TokenType::BangEqual, "!=", 2);
                    else
                        throw runtime_error("Line " + to_string(line) +
                                            ": unexpected '!'");
                    break;

                case '<':
                    if (peek() == '=')
                        emit(TokenType::LessEqual, "<=", 2);
                    else
                        emit(TokenType::Less, "<");
                    break;

                case '>':
                    if (peek() == '=')
                        emit(TokenType::GreaterEqual, ">=", 2);
                    else
                        emit(TokenType::Greater, ">");
                    break;

                default:
                    throw runtime_error("Line " + to_string(line) +
                                        ": unexpected character '" + c + "'");
            }
        }

        tokens.push_back({TokenType::End, "", line});
        return tokens;
    }
};

// ==========================================
// VALUES AND AST
// ==========================================

vector<Token> tokenize(string source) {
    Lexer lexer(move(source));
    return lexer.tokenize();
}

} // namespace intent
