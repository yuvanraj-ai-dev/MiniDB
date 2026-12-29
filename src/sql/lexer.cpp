#include "sql/lexer.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <unordered_map>

namespace minidb {

namespace {
TokenType LookupKeyword(const std::string& word) {
    static const std::unordered_map<std::string, TokenType> kKeywords = {
        {"CREATE", TokenType::CREATE},
        {"TABLE", TokenType::TABLE},
        {"PRIMARY", TokenType::PRIMARY},
        {"KEY", TokenType::KEY},
        {"INT", TokenType::INT},
        {"INTEGER", TokenType::INT},
        {"TEXT", TokenType::TEXT},
        {"VARCHAR", TokenType::TEXT},
        {"INSERT", TokenType::INSERT},
        {"INTO", TokenType::INTO},
        {"VALUES", TokenType::VALUES},
        {"SELECT", TokenType::SELECT},
        {"FROM", TokenType::FROM},
        {"WHERE", TokenType::WHERE},
        {"AND", TokenType::AND},
    };
    std::string upper = word;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    auto it = kKeywords.find(upper);
    return it == kKeywords.end() ? TokenType::IDENTIFIER : it->second;
}
}  // namespace

Lexer::Lexer(std::string input) : input_(std::move(input)) {}

void Lexer::SkipWhitespace() {
    while (pos_ < input_.size() && std::isspace(static_cast<unsigned char>(input_[pos_]))) {
        ++pos_;
    }
}

Token Lexer::ReadIdentifierOrKeyword() {
    std::size_t start = pos_;
    while (pos_ < input_.size() &&
           (std::isalnum(static_cast<unsigned char>(input_[pos_])) || input_[pos_] == '_')) {
        ++pos_;
    }
    std::string word = input_.substr(start, pos_ - start);
    return Token{LookupKeyword(word), std::move(word), start};
}

Token Lexer::ReadNumber() {
    std::size_t start = pos_;
    if (input_[pos_] == '-') {
        ++pos_;
    }
    if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
        throw std::runtime_error("Invalid numeric literal at position " + std::to_string(start));
    }
    while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
        ++pos_;
    }
    return Token{TokenType::INT_LITERAL, input_.substr(start, pos_ - start), start};
}

Token Lexer::ReadString() {
    std::size_t start = pos_;
    char quote = input_[pos_++];
    std::string value;
    bool closed = false;
    while (pos_ < input_.size()) {
        char c = input_[pos_++];
        if (c == quote) {
            if (pos_ < input_.size() && input_[pos_] == quote) {
                value.push_back(quote);
                ++pos_;
            } else {
                closed = true;
                break;
            }
        } else {
            value.push_back(c);
        }
    }
    if (!closed) {
        throw std::runtime_error("Unterminated string literal at position " + std::to_string(start));
    }
    return Token{TokenType::STRING_LITERAL, std::move(value), start};
}

std::vector<Token> Lexer::Tokenize() {
    std::vector<Token> tokens;
    while (true) {
        SkipWhitespace();
        if (pos_ >= input_.size()) {
            tokens.push_back(Token{TokenType::END_OF_INPUT, "", pos_});
            break;
        }
        char c = input_[pos_];
        std::size_t start = pos_;

        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            tokens.push_back(ReadIdentifierOrKeyword());
        } else if (std::isdigit(static_cast<unsigned char>(c)) ||
                   (c == '-' && pos_ + 1 < input_.size() &&
                    std::isdigit(static_cast<unsigned char>(input_[pos_ + 1])))) {
            tokens.push_back(ReadNumber());
        } else if (c == '\'') {
            tokens.push_back(ReadString());
        } else if (c == '(') {
            ++pos_;
            tokens.push_back(Token{TokenType::LPAREN, "(", start});
        } else if (c == ')') {
            ++pos_;
            tokens.push_back(Token{TokenType::RPAREN, ")", start});
        } else if (c == ',') {
            ++pos_;
            tokens.push_back(Token{TokenType::COMMA, ",", start});
        } else if (c == ';') {
            ++pos_;
            tokens.push_back(Token{TokenType::SEMICOLON, ";", start});
        } else if (c == '*') {
            ++pos_;
            tokens.push_back(Token{TokenType::STAR, "*", start});
        } else if (c == '=') {
            ++pos_;
            tokens.push_back(Token{TokenType::EQ, "=", start});
        } else if (c == '!' && pos_ + 1 < input_.size() && input_[pos_ + 1] == '=') {
            pos_ += 2;
            tokens.push_back(Token{TokenType::NEQ, "!=", start});
        } else if (c == '<') {
            if (pos_ + 1 < input_.size() && input_[pos_ + 1] == '=') {
                pos_ += 2;
                tokens.push_back(Token{TokenType::LTE, "<=", start});
            } else if (pos_ + 1 < input_.size() && input_[pos_ + 1] == '>') {
                pos_ += 2;
                tokens.push_back(Token{TokenType::NEQ, "<>", start});
            } else {
                ++pos_;
                tokens.push_back(Token{TokenType::LT, "<", start});
            }
        } else if (c == '>') {
            if (pos_ + 1 < input_.size() && input_[pos_ + 1] == '=') {
                pos_ += 2;
                tokens.push_back(Token{TokenType::GTE, ">=", start});
            } else {
                ++pos_;
                tokens.push_back(Token{TokenType::GT, ">", start});
            }
        } else {
            throw std::runtime_error(std::string("Unexpected character '") + c + "' at position " +
                                     std::to_string(start));
        }
    }
    return tokens;
}

}  // namespace minidb
