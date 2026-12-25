#pragma once

#include <string>

namespace intent {

enum class TokenType {
    Number, String, Identifier, Newline, End,
    Plus, Minus, Star, Slash,
    Equal, EqualEqual, BangEqual,
    Less, LessEqual, Greater, GreaterEqual,
    LeftParen, RightParen, LeftBrace, RightBrace, LeftBracket, RightBracket, Comma,
    And, Or, Not
};

struct Token {
    TokenType type;
    std::string text;
    int line;
};

}
