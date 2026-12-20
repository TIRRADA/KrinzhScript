#pragma once
#include <string>

namespace krz {

enum class TokenType {
    //ключевые слова
    KwCeloe, KwDrob, KwVernoLi, KwBukva, KwStroka, KwStaya, KwPustota,
    KwVerny, KwKormi, KwVypluni, KwMozhet, KwInache, KwPokaNeNadoelo,
    KwKrutiBaraban, KwGonimDalshe, KwSvalivaem, KwTeleport,
    KwNeFakt, KwITochka, KwIliKak,
    //идентификатор
    Identifier,
    //литералы
    IntLit, DoubleLit, BoolLit, CharLit, StringLit,
    //операторы
    Plus, Minus, Star, Slash, Percent,
    Assign, Eq, NotEq, Less, Greater, LessEq, GreaterEq,
    ShiftIn,
    ShiftOut,
    //разделители
    LParen, RParen, LBrace, RBrace, LBracket, RBracket,
    Semicolon, Comma, Colon, At,
    //служебные
    Unknown, EndOfFile
};

enum class TokenCategory {
    Keyword, Identifier, Literal, Operator, Delimiter, Unknown, EndOfFile
};

struct Token {
    TokenType type;
    std::string text;
    int line;
    int column;
};

inline TokenCategory categoryOf(TokenType t) {
    if (t == TokenType::EndOfFile) return TokenCategory::EndOfFile;
    if (t == TokenType::Unknown) return TokenCategory::Unknown;
    if (t == TokenType::Identifier) return TokenCategory::Identifier;
    if (t >= TokenType::KwCeloe && t <= TokenType::KwIliKak) return TokenCategory::Keyword;
    if (t >= TokenType::IntLit && t <= TokenType::StringLit) return TokenCategory::Literal;
    if (t >= TokenType::Plus && t <= TokenType::ShiftOut) return TokenCategory::Operator;
    return TokenCategory::Delimiter;
}

inline const char* categoryName(TokenCategory c) {
    switch (c) {
    case TokenCategory::Keyword: return "keyword";
    case TokenCategory::Identifier: return "id";
    case TokenCategory::Literal: return "literal";
    case TokenCategory::Operator: return "operator";
    case TokenCategory::Delimiter: return "delimiter";
    case TokenCategory::Unknown: return "unknown";
    case TokenCategory::EndOfFile: return "eof";
    }
    return "?";
}

inline const char* typeName(TokenType t) {
    switch (t) {
#define KRZ_CASE(x) case TokenType::x: return #x;
    KRZ_CASE(KwCeloe) KRZ_CASE(KwDrob) KRZ_CASE(KwVernoLi) KRZ_CASE(KwBukva)
    KRZ_CASE(KwStroka) KRZ_CASE(KwStaya) KRZ_CASE(KwPustota) KRZ_CASE(KwVerny)
    KRZ_CASE(KwKormi) KRZ_CASE(KwVypluni) KRZ_CASE(KwMozhet) KRZ_CASE(KwInache)
    KRZ_CASE(KwPokaNeNadoelo) KRZ_CASE(KwKrutiBaraban) KRZ_CASE(KwGonimDalshe)
    KRZ_CASE(KwSvalivaem) KRZ_CASE(KwTeleport) KRZ_CASE(KwNeFakt)
    KRZ_CASE(KwITochka) KRZ_CASE(KwIliKak)
    KRZ_CASE(Identifier)
    KRZ_CASE(IntLit) KRZ_CASE(DoubleLit) KRZ_CASE(BoolLit) KRZ_CASE(CharLit) KRZ_CASE(StringLit)
    KRZ_CASE(Plus) KRZ_CASE(Minus) KRZ_CASE(Star) KRZ_CASE(Slash) KRZ_CASE(Percent)
    KRZ_CASE(Assign) KRZ_CASE(Eq) KRZ_CASE(NotEq) KRZ_CASE(Less) KRZ_CASE(Greater)
    KRZ_CASE(LessEq) KRZ_CASE(GreaterEq) KRZ_CASE(ShiftIn) KRZ_CASE(ShiftOut)
    KRZ_CASE(LParen) KRZ_CASE(RParen) KRZ_CASE(LBrace) KRZ_CASE(RBrace)
    KRZ_CASE(LBracket) KRZ_CASE(RBracket) KRZ_CASE(Semicolon) KRZ_CASE(Comma)
    KRZ_CASE(Colon) KRZ_CASE(At) KRZ_CASE(Unknown) KRZ_CASE(EndOfFile)
#undef KRZ_CASE
    }
    return "?";
}

}
