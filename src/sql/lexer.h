#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace minidb {

enum class TokenType {
    END_OF_INPUT,
    IDENTIFIER,
    INT_LITERAL,
    STRING_LITERAL,

    // Keywords
    CREATE,
    TABLE,
    PRIMARY,
    KEY,
    INT,
    TEXT,
    INSERT,
    INTO,
    VALUES,
    SELECT,
    FROM,
    WHERE,
    AND,

    // Punctuation & operators
    LPAREN,
    RPAREN,
    COMMA,
    SEMICOLON,
    STAR,
    EQ,
    NEQ,
    LT,
    LTE,
    GT,
    GTE,
};

struct Token {
    TokenType type{TokenType::END_OF_INPUT};
    std::string lexeme;
    std::size_t pos{0};
};

class Lexer {
public:
    explicit Lexer(std::string input);
    std::vector<Token> Tokenize();

private:
    void SkipWhitespace();
    Token ReadIdentifierOrKeyword();
    Token ReadNumber();
    Token ReadString();

    std::string input_;
    std::size_t pos_{0};
};

}  // namespace minidb
