#pragma once

#include "semantic.h"
#include "token.h"
#include <string>
#include <vector>

namespace krz {

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);

    // true, если синтаксических ошибок нет.
    // Семантические ошибки смотри в semanticErrors() (они достоверны, только если parse() вернул true).
    bool parse();

    const std::vector<std::string>& errors() const { return m_errors; }
    const std::vector<std::string>& semanticErrors() const { return m_sem.errors(); }

private:
    bool parseOnce();

    const Token& current() const;
    bool check(TokenType type) const;
    bool match(TokenType type);
    bool expect(TokenType type, const std::string& expected);
    bool expectSoft(TokenType type, const std::string& expected);
    std::string describeCurrent() const;
    void addError(const std::string& message);

    bool isTypeStart() const;
    bool isTypeVoidStart() const;
    bool isStatementStart() const;
    void syncStatement();   // восстановление после ошибки внутри блока
    void syncTopLevel();    // восстановление после ошибки на верхнем уровне

    bool program();
    bool startOfLine();
    bool restOfLine(const SemType& declType, const Token& nameTok);

    bool typeVoid();
    bool type();
    bool tp();
    bool paramList();
    bool param();
    bool declaration();

    bool block(bool newScope = true);
    bool statement();
    bool idStatement();

    bool returnStatement();
    bool inputStatement();
    bool outputStatement();
    bool ifStatement();
    bool whileStatement();
    bool forStatement();
    bool forStatementImpl();
    bool forInit();
    bool forUpdate();

    bool expression();
    bool logicalOr();
    bool logicalAnd();
    bool compar();
    bool add();
    bool mult();
    bool uno();
    bool simple();
    bool argumentList();

    std::vector<Token> m_tokens;
    std::size_t m_pos = 0;
    std::vector<std::string> m_errors;
    std::size_t m_lastErrorPos = static_cast<std::size_t>(-1);

    Semantic m_sem;
    SemType m_lastType;   // тип, разобранный последним вызовом type()/typeVoid()
};

} // namespace krz
