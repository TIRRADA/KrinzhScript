 #include "lexer.h"
#include <array>
#include <utility>

namespace krz {
namespace {

bool isLetter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
bool isDigit(char c) {
    return c >= '0' && c <= '9';
}
bool isUtf8Continuation(char c) {
    return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

char unescape(char c) {
    switch (c) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case '0': return '\0';
    default:  return c;
    }
}

class KeywordTrie {
public:
    KeywordTrie() {
        m_nodes.emplace_back();
        //типы
        insert("celoe", TokenType::KwCeloe);
        insert("drob", TokenType::KwDrob);
        insert("verno_li", TokenType::KwVernoLi);
        insert("bukva", TokenType::KwBukva);
        insert("stroka", TokenType::KwStroka);
        insert("staya", TokenType::KwStaya);
        insert("pustota", TokenType::KwPustota);
        //инструкции
        insert("verny", TokenType::KwVerny);
        insert("kormi", TokenType::KwKormi);
        insert("vypluni", TokenType::KwVypluni);
        insert("mozhet", TokenType::KwMozhet);
        insert("inache", TokenType::KwInache);
        insert("poka_ne_nadoelo", TokenType::KwPokaNeNadoelo);
        insert("kruti_baraban", TokenType::KwKrutiBaraban);
        insert("gonim_dalshe", TokenType::KwGonimDalshe);
        insert("svalivaem", TokenType::KwSvalivaem);
        insert("teleport", TokenType::KwTeleport);
        //логические операции
        insert("ne_fakt", TokenType::KwNeFakt);
        insert("i_tochka", TokenType::KwITochka);
        insert("ili_kak", TokenType::KwIliKak);
        //булевы литералы
        insert("da", TokenType::BoolLit);
        insert("net", TokenType::BoolLit);
    }

    TokenType lookup(const std::string &word) const {
        int cur = 0;
        for (char ch : word) {
            int next = m_nodes[cur].next[static_cast<unsigned char>(ch)];
            if (next < 0){
                return TokenType::Identifier;
            }
            cur = next;
        }
        return m_nodes[cur].terminal ? m_nodes[cur].type : TokenType::Identifier;
    }

private:
    struct Node {
        std::array<int, 128> next;
        bool terminal = false;
        TokenType type = TokenType::Identifier;
        Node() { next.fill(-1); }
    };

    void insert(const char *word, TokenType type) {
        int cur = 0;
        for (; *word; ++word) {
            int idx = static_cast<unsigned char>(*word);
            if (m_nodes[cur].next[idx] < 0) {
                m_nodes[cur].next[idx] = static_cast<int>(m_nodes.size());
                m_nodes.emplace_back();
            }
            cur = m_nodes[cur].next[idx];
        }
        m_nodes[cur].terminal = true;
        m_nodes[cur].type = type;
    }

    std::vector<Node> m_nodes;
};

const KeywordTrie &keywords() {
    static const KeywordTrie trie;
    return trie;
}

}

Lexer::Lexer(std::string source) : m_src(std::move(source)) {
    if (m_src.size() >= 3 &&
        static_cast<unsigned char>(m_src[0]) == 0xEF &&
        static_cast<unsigned char>(m_src[1]) == 0xBB &&
        static_cast<unsigned char>(m_src[2]) == 0xBF){
        m_pos = 3;
    }
}

char Lexer::peek(size_t offset) const {
    return m_pos + offset < m_src.size() ? m_src[m_pos + offset] : '\0';
}

char Lexer::advance() {
    char c = m_src[m_pos++];
    if (c == '\n'){
        m_line++;
        m_col = 1;
    }
    else if (!isUtf8Continuation(c)){
        m_col++;
    }
    return c;
}

void Lexer::skipWhitespace() {
    while (!eof()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n'){
            advance();
        }
        else{
            break;
        }
    }
}

Token Lexer::make(TokenType type, std::string text, int line, int col) {
    return Token{type, std::move(text), line, col};
}

void Lexer::error(int line, int col, const std::string &message) {
    m_errors.push_back("строка " + std::to_string(line) + ", столбец " + std::to_string(col) + ": " + message);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> out;
    while (true) {
        skipWhitespace();
        if (eof()) {
            out.push_back(make(TokenType::EndOfFile, "", m_line, m_col));
            break;
        }
        char c = peek();
        if (isLetter(c)) out.push_back(lexIdentifier());
        else if (isDigit(c)) out.push_back(lexNumber());
        else if (c == '"') out.push_back(lexString());
        else if (c == '\'') out.push_back(lexChar());
        else out.push_back(lexOperator());
    }
    return out;
}

Token Lexer::lexIdentifier() {
    int line = m_line, col = m_col;
    std::string word;
    while (isLetter(peek()) || isDigit(peek()) || peek() == '_'){
        word += advance();
    }
    return make(keywords().lookup(word), word, line, col);
}

Token Lexer::lexNumber() {
    int line = m_line, col = m_col;
    std::string num;
    while (isDigit(peek())){
        num += advance();
    }
    if (peek() == '.' && isDigit(peek(1))){
        num += advance();
        while (isDigit(peek())){
            num += advance();
        }
        return make(TokenType::DoubleLit, num, line, col);
    }
    return make(TokenType::IntLit, num, line, col);
}

Token Lexer::lexString() {
    int line = m_line, col = m_col;
    advance();
    std::string value;
    while (true) {
        if(eof() || peek() == '\n'){
            error(line, col, "строка не закрыта (нет закрывающей \")");
            return make(TokenType::Unknown, "\"" + value, line, col);
        }
        char c = advance();
        if(c == '"'){
            return make(TokenType::StringLit, value, line, col);
        }
        if(c == '\\'){
            if (eof()) {
                continue;
            }
            value += unescape(advance());
        }
        else{
            value += c;
        }
    }
}

Token Lexer::lexChar() {
    int line = m_line, col = m_col;
    advance();
    if(eof() || peek() == '\n'){
        error(line, col, "символьный литерал не закрыт");
        return make(TokenType::Unknown, "'", line, col);
    }
    if(peek() == '\''){
        advance();
        error(line, col, "пустой символьный литерал ''");
        return make(TokenType::Unknown, "''", line, col);
    }
    std::string value;
    if(peek() == '\\'){
        advance();
        if(!eof()){
            value += unescape(advance());
        }
    }
    else{
        value += advance();
        while(isUtf8Continuation(peek())){
            value += advance();
        }
    }
    if(peek() == '\''){
        advance();
        return make(TokenType::CharLit, value, line, col);
    }
    error(line, col, "символьный литерал не закрыт (ожидался ')");
    return make(TokenType::Unknown, "'" + value, line, col);
}

Token Lexer::lexOperator() {
    int line = m_line, col = m_col;
    auto one = [&](TokenType t){
        return make(t, std::string(1, advance()), line, col);
    };
    auto many = [&](TokenType t, int n){
        std::string s;
        for (int i = 0; i < n; ++i) s += advance();
        return make(t, s, line, col);
    };

    switch (static_cast<unsigned char>(peek())) {
    case '+': return one(TokenType::Plus);
    case '-': return one(TokenType::Minus);
    case '*': return one(TokenType::Star);
    case '/': return one(TokenType::Slash);
    case '%': return one(TokenType::Percent);
    case '(': return one(TokenType::LParen);
    case ')': return one(TokenType::RParen);
    case '{': return one(TokenType::LBrace);
    case '}': return one(TokenType::RBrace);
    case '[': return one(TokenType::LBracket);
    case ']': return one(TokenType::RBracket);
    case ';': return one(TokenType::Semicolon);
    case ',': return one(TokenType::Comma);
    case ':': return one(TokenType::Colon);
    case '@': return one(TokenType::At);
    case '=':
        if(peek(1) == '=' && peek(2) == '=') return many(TokenType::Eq, 3);
        return one(TokenType::Assign);
    case '!':
        if(peek(1) == '=' && peek(2) == '=') return many(TokenType::NotEq, 3);
        break;
    case '<':
        if (peek(1) == '<') return many(TokenType::ShiftOut, 2);
        if (peek(1) == '=') return many(TokenType::LessEq, 2);
        return one(TokenType::Less);
    case '>':
        if (peek(1) == '>') return many(TokenType::ShiftIn, 2);
        if (peek(1) == '=') return many(TokenType::GreaterEq, 2);
        return one(TokenType::Greater);
    case 0xC2:
        if(peek(1) == static_cast<char>(0xAB)) return many(TokenType::ShiftOut, 2);
        if(peek(1) == static_cast<char>(0xBB)) return many(TokenType::ShiftIn, 2);
        break;
    default:
        break;
    }
    std::string bad;
    bad += advance();
    while(isUtf8Continuation(peek())){
        bad += advance();
    }
    error(line, col, "неизвестный символ '" + bad + "'");
    return make(TokenType::Unknown, bad, line, col);
}

}
