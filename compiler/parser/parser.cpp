#include "intent/parser.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace intent {
using namespace std;

class Parser {
    vector<Token> tokens;
    size_t pos = 0;
    int loopDepth = 0;
    int functionDepth = 0;

    template <typename T>
    unique_ptr<T> locate(unique_ptr<T> statement, int line) {
        statement->line = line;
        return statement;
    }

    const Token& cur() const {
        return tokens[pos];
    }

    const Token& prev() const {
        return tokens[pos - 1];
    }

    bool check(TokenType t) const {
        return cur().type == t;
    }

    bool isWord(const string& w) const {
        return check(TokenType::Identifier) && cur().text == w;
    }

    Token advance() {
        Token t = cur();

        if (!check(TokenType::End))
            ++pos;

        return t;
    }

    bool match(TokenType t) {
        if (check(t)) {
            advance();
            return true;
        }

        return false;
    }

    Token expect(TokenType t, const string& message) {
        if (!check(t))
            throw runtime_error("Line " + to_string(cur().line) +
                                ": " + message);

        return advance();
    }

    void skipLines() {
        while (match(TokenType::Newline)) {}
    }

    // Expression precedence:
    // Primary -> Unary -> Factor -> Term -> Comparison -> Equality

    unique_ptr<Expr> primary() {
        if (match(TokenType::Number)) {
            const Token& number = prev();
            try {
                return make_unique<LiteralExpr>(Value::num(stod(number.text)));
            } catch (const invalid_argument&) {
                throw runtime_error("Line " + to_string(number.line) +
                                    ": invalid numeric literal '" +
                                    number.text + "'");
            } catch (const out_of_range&) {
                throw runtime_error("Line " + to_string(number.line) +
                                    ": invalid numeric literal '" +
                                    number.text + "'");
            }
        }

        if (match(TokenType::String))
            return make_unique<LiteralExpr>(
                Value::str(prev().text));

        if (isWord("true")) {
            advance();
            return make_unique<LiteralExpr>(Value::boo(true));
        }

        if (isWord("false")) {
            advance();
            return make_unique<LiteralExpr>(Value::boo(false));
        }

        if (match(TokenType::Identifier)) {
            string name = prev().text;
            if (match(TokenType::LeftParen)) {
                vector<unique_ptr<Expr>> args;
                if (!check(TokenType::RightParen)) {
                    do {
                        args.push_back(expression());
                    } while (match(TokenType::Comma));
                }
                expect(TokenType::RightParen, "expected ')' after arguments");
                return make_unique<CallExpr>(name, move(args));
            }
            if (match(TokenType::LeftBracket)) {
                auto idx = expression();
                expect(TokenType::RightBracket, "expected ']' after array index");
                return make_unique<IndexExpr>(name, move(idx));
            }
            return make_unique<VariableExpr>(name);
        }

        if (match(TokenType::LeftBracket)) {
            vector<unique_ptr<Expr>> elements;
            if (!check(TokenType::RightBracket)) {
                do { elements.push_back(expression()); } while (match(TokenType::Comma));
            }
            expect(TokenType::RightBracket, "expected ']' after array elements");
            return make_unique<ArrayExpr>(move(elements));
        }

        if (match(TokenType::LeftParen)) {
            auto e = expression();

            expect(TokenType::RightParen, "expected ')'");
            return e;
        }

        throw runtime_error("Line " + to_string(cur().line) +
                            ": expected expression");
    }

    unique_ptr<Expr> unary() {
        if (match(TokenType::Minus))
            return make_unique<UnaryExpr>(TokenType::Minus, unary());
        if (match(TokenType::Not))
            return make_unique<UnaryExpr>(TokenType::Not, unary());

        return primary();
    }

    unique_ptr<Expr> factor() {
        auto e = unary();

        while (check(TokenType::Star) || check(TokenType::Slash)) {
            TokenType op = advance().type;
            e = make_unique<BinaryExpr>(move(e), op, unary());
        }

        return e;
    }

    unique_ptr<Expr> term() {
        auto e = factor();

        while (check(TokenType::Plus) || check(TokenType::Minus)) {
            TokenType op = advance().type;
            e = make_unique<BinaryExpr>(move(e), op, factor());
        }

        return e;
    }

    unique_ptr<Expr> comparison() {
        auto e = term();

        while (check(TokenType::Less) ||
               check(TokenType::LessEqual) ||
               check(TokenType::Greater) ||
               check(TokenType::GreaterEqual)) {

            TokenType op = advance().type;
            e = make_unique<BinaryExpr>(move(e), op, term());
        }

        return e;
    }

    unique_ptr<Expr> equality() {
        auto e = comparison();

        while (check(TokenType::EqualEqual) ||
               check(TokenType::BangEqual)) {

            TokenType op = advance().type;
            e = make_unique<BinaryExpr>(move(e), op, comparison());
        }

        return e;
    }

    unique_ptr<Expr> logicalAnd() {
        auto e = equality();
        while (match(TokenType::And))
            e = make_unique<BinaryExpr>(move(e), TokenType::And, equality());
        return e;
    }

    unique_ptr<Expr> expression() {
        auto e = logicalAnd();
        while (match(TokenType::Or))
            e = make_unique<BinaryExpr>(move(e), TokenType::Or, logicalAnd());
        return e;
    }

    vector<unique_ptr<Stmt>> block() {
        expect(TokenType::LeftBrace, "expected '{' to start block");

        skipLines();

        vector<unique_ptr<Stmt>> body;

        while (!check(TokenType::RightBrace) &&
               !check(TokenType::End)) {

            body.push_back(statement());

            if (!check(TokenType::RightBrace) &&
                !check(TokenType::End) &&
                !check(TokenType::Newline)) {

                throw runtime_error("Line " + to_string(cur().line) +
                                    ": expected newline or '}' after statement");
            }

            skipLines();
        }

        expect(TokenType::RightBrace, "expected '}' to close block");

        return body;
    }

    unique_ptr<Stmt> statement() {
        const int statementLine = cur().line;

        if (isWord("import")) {
            advance();
            Token path = expect(TokenType::String, "expected quoted module path");
            return locate(make_unique<ImportStmt>(path.text), statementLine);
        }

        if (isWord("break") || isWord("continue")) {
            bool isBreak = isWord("break");
            advance();
            if (loopDepth == 0)
                throw runtime_error("Line " + to_string(statementLine) +
                                    ": " + (isBreak ? "break" : "continue") +
                                    " is only valid inside a loop");
            return locate(make_unique<LoopControlStmt>(isBreak), statementLine);
        }

        // FUNCTION definition: function name(type param, ...) { ... }
        if (isWord("function")) {
            advance();
            Token name = expect(TokenType::Identifier, "expected function name");
            expect(TokenType::LeftParen, "expected '(' after function name");
            vector<pair<string, ValueType>> params;
            if (!check(TokenType::RightParen)) {
                do {
                    string typeWord = expect(TokenType::Identifier, "expected parameter type").text;
                    ValueType type;
                    if (typeWord == "number") type = ValueType::Number;
                    else if (typeWord == "string") type = ValueType::String;
                    else if (typeWord == "boolean") type = ValueType::Boolean;
                    else throw runtime_error("Line " + to_string(cur().line) + ": unsupported parameter type " + typeWord);
                    Token paramName = expect(TokenType::Identifier, "expected parameter name");
                    if (any_of(params.begin(), params.end(),
                               [&](const auto& parameter) {
                                   return parameter.first == paramName.text;
                               }))
                        throw runtime_error("Line " + to_string(paramName.line) +
                                            ": duplicate parameter name '" +
                                            paramName.text + "'");
                    params.push_back({paramName.text, type});
                } while (match(TokenType::Comma));
            }
            expect(TokenType::RightParen, "expected ')' after parameters");
            skipLines();
            const int enclosingLoopDepth = loopDepth;
            loopDepth = 0;
            ++functionDepth;
            auto body = block();
            --functionDepth;
            loopDepth = enclosingLoopDepth;
            return locate(make_unique<FunctionStmt>(name.text, move(params), move(body)),
                          statementLine);
        }

        if (isWord("return")) {
            if (functionDepth == 0)
                throw runtime_error("Line " + to_string(statementLine) +
                                    ": return is only valid inside a function");
            advance();
            return locate(make_unique<ReturnStmt>(expression()), statementLine);
        }

        // SHOW
        if (isWord("show")) {
            advance();
            return locate(make_unique<ShowStmt>(expression()), statementLine);
        }

        // Typed variable declaration
        if (isWord("number") ||
            isWord("string") ||
            isWord("boolean")) {

            string typeWord = advance().text;

            ValueType type =
                typeWord == "number" ? ValueType::Number :
                typeWord == "string" ? ValueType::String :
                ValueType::Boolean;

            bool arrayType = false;
            if (match(TokenType::LeftBracket)) { expect(TokenType::RightBracket, "expected ']' in array type"); arrayType = true; }
            Token name = expect(TokenType::Identifier, "expected variable name after type");
            expect(TokenType::Equal, "expected '=' in declaration");
            if (arrayType) {
                if (type != ValueType::Number) throw runtime_error("Line " + to_string(statementLine) + ": only number[] arrays are supported");
                return locate(make_unique<DeclareStmt>(name.text, ValueType::NumberArray, expression()),
                              statementLine);
            }
            return locate(make_unique<DeclareStmt>(name.text, type, expression()),
                          statementLine);
        }

        // IF / ELSE
        if (isWord("if")) {
            advance();

            auto cond = expression();

            skipLines();

            auto yes = block();

            const size_t afterYesBlock = pos;
            skipLines();

            vector<unique_ptr<Stmt>> no;

            if (isWord("else")) {
                advance();
                skipLines();
                no = block();
            } else {
                pos = afterYesBlock;
            }

            return locate(make_unique<IfStmt>(
                move(cond), move(yes), move(no)
            ), statementLine);
        }

        // WHILE
        if (isWord("while")) {
            advance();

            auto cond = expression();

            skipLines();

            ++loopDepth;
            auto body = block();
            --loopDepth;

            return locate(make_unique<WhileStmt>(
                move(cond), move(body)
            ), statementLine);
        }

        // Assignment
        if (check(TokenType::Identifier)) {
            string name = advance().text;
            if (match(TokenType::LeftBracket)) {
                auto idx = expression();
                expect(TokenType::RightBracket, "expected ']' after array index");
                expect(TokenType::Equal, "expected '=' in array assignment");
                return locate(make_unique<ArrayAssignStmt>(name, move(idx), expression()),
                              statementLine);
            }
            expect(TokenType::Equal, "expected '=' in assignment");
            return locate(make_unique<AssignStmt>(name, expression()), statementLine);
        }

        throw runtime_error("Line " + to_string(cur().line) +
                            ": unrecognized statement");
    }

public:
    explicit Parser(vector<Token> t) : tokens(move(t)) {}

    vector<unique_ptr<Stmt>> parse() {
        vector<unique_ptr<Stmt>> program;

        skipLines();

        while (!check(TokenType::End)) {
            program.push_back(statement());

            if (!check(TokenType::End) &&
                !check(TokenType::Newline)) {

                throw runtime_error("Line " + to_string(cur().line) +
                                   ": expected newline after statement");
            }

            skipLines();
        }

        return program;
    }
};

vector<unique_ptr<Stmt>> parseProgram(vector<Token> tokens) {
    Parser parser(move(tokens));
    return parser.parse();
}

} // namespace intent
