#pragma once
#include "token.h"
#include <string>
#include <vector>

namespace krz {
class Lexer {
public:
    explicit Lexer(std::string source);

    std::vector<Token> tokenize();
    const std::vector<std::string>& errors() const { return m_errors; }

private:
    bool eof() const { return m_pos >= m_src.size(); }
    char peek(size_t offset = 0) const;
    char advance();
    void skipWhitespace();

    Token lexIdentifier();
    Token lexNumber();
    Token lexString();
    Token lexChar();
    Token lexOperator();

    static Token make(TokenType type, std::string text, int line, int col);
    void error(int line, int col, const std::string &message);

    std::string m_src;
    size_t m_pos = 0;
    int m_line = 1;
    int m_col = 1;
    std::vector<std::string> m_errors;
};

}
