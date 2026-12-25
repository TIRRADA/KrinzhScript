#include "Parser.h"

namespace krz {

Parser::Parser(const std::vector<Token>& tokens)
    : m_tokens(tokens) {}

const Token& Parser::current() const {
    static const Token eofToken{TokenType::EndOfFile, "", 1, 1};
    if (m_pos < m_tokens.size()){
        return m_tokens[m_pos];
    }
    return eofToken;
}

bool Parser::check(TokenType type) const {
    return current().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)){
        return false;
    }
    if (m_pos < m_tokens.size())
        ++m_pos;
    return true;
}

bool Parser::expect(TokenType type, const std::string& expected) {
    if (match(type)){
        return true;
    }

    addError("ожидалось " + expected + ", получено " + describeCurrent());
    return false;
}

bool Parser::expectSoft(TokenType type, const std::string& expected) {
    if (match(type)) {
        return true;
    }
    addError("ожидалось " + expected + ", получено " + describeCurrent());
    return true;
}

std::string Parser::describeCurrent() const {
    if (check(TokenType::EndOfFile)){
        return "конец файла";
    }
    return "'" + current().text + "'";
}

void Parser::addError(const std::string& message) {
    if (m_pos == m_lastErrorPos){
        return;
    }
    m_lastErrorPos = m_pos;

    const Token& token = current();
    m_errors.push_back(
        "строка " + std::to_string(token.line) +
        ", столбец " + std::to_string(token.column) + ": " + message
    );
}

bool Parser::isTypeStart() const {
    return check(TokenType::KwCeloe) ||
           check(TokenType::KwDrob) ||
           check(TokenType::KwVernoLi) ||
           check(TokenType::KwBukva) ||
           check(TokenType::KwStroka) ||
           check(TokenType::KwStaya);
}

bool Parser::isTypeVoidStart() const {
    return isTypeStart() || check(TokenType::KwPustota);
}

bool Parser::parse() {
    m_pos = 0;
    m_errors.clear();
    m_lastErrorPos = static_cast<std::size_t>(-1);
    program();

    if (!check(TokenType::EndOfFile)) {
        addError("после завершения программы обнаружены лишние токены");
        return false;
    }

    return m_errors.empty();
}

bool Parser::program() {
    while (!check(TokenType::EndOfFile)) {
        const std::size_t oldPos = m_pos;
        if (!startOfLine()) {
            syncTopLevel();
            if (m_pos == oldPos && !check(TokenType::EndOfFile)){
                ++m_pos;
            }
        }
        else if (m_pos == oldPos) {
            addError("синтаксический анализатор не смог продолжить разбор");
            ++m_pos;
        }
    }
    return m_errors.empty();
}

bool Parser::startOfLine() {
    if (!typeVoid()){
        return false;
    }
    if (!expect(TokenType::Identifier, "идентификатор")){
        return false;
    }
    return restOfLine();
}

bool Parser::restOfLine() {
    if (match(TokenType::LParen)) {
        if (!check(TokenType::RParen) && !paramList()){
            return false;
        }
        if (!expectSoft(TokenType::RParen, "')'")){
            return false;
        }
        return block();
    }

    if (match(TokenType::Semicolon)){
        return true;
    }

    if (match(TokenType::Assign)) {
        if (!expression()){
            return false;
        }
        return expectSoft(TokenType::Semicolon, "';'");
    }

    addError("после имени верхнеуровневой конструкции ожидались '(', ';' или '='");
    return false;
}

bool Parser::typeVoid() {
    if (match(TokenType::KwPustota)){
        return true;
    }
    return type();
}

bool Parser::type() {
    if (match(TokenType::KwStaya)) {
        if (!expect(TokenType::Less, "'<'")){
            return false;
        }
        if (!tp()){
            return false;
        }
        return expect(TokenType::Greater, "'>'");
    }
    return tp();
}

bool Parser::tp() {
    if (match(TokenType::KwCeloe) ||
        match(TokenType::KwDrob) ||
        match(TokenType::KwVernoLi) ||
        match(TokenType::KwBukva) ||
        match(TokenType::KwStroka)){
        return true;
    }

    addError("ожидался базовый тип данных");
    return false;
}

bool Parser::paramList() {
    if (!param()){
        return false;
    }

    while (match(TokenType::Comma)) {
        if (!param()){
            return false;
        }
    }
    return true;
}

bool Parser::param() {
    if (!type()){
        return false;
    }
    return expect(TokenType::Identifier, "имя параметра");
}

bool Parser::declaration() {
    if (!type()){
        return false;
    }
    if (!expect(TokenType::Identifier, "имя переменной")){
        return false;
    }

    if (match(TokenType::Assign)){
        if (!expression()){
            return false;
        }
    }
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::block() {
    if (!expect(TokenType::LBrace, "'{'")){
        return false;
    }

    while (!check(TokenType::RBrace)) {
        if (check(TokenType::EndOfFile)) {
            addError("блок не закрыт: ожидалась '}'");
            return false;
        }

        const std::size_t oldPos = m_pos;
        if (!statement()) {
            syncStatement();
            if (m_pos == oldPos && !check(TokenType::RBrace) && !check(TokenType::EndOfFile))
                ++m_pos;
        } else if (m_pos == oldPos) {
            addError("ошибка разбора инструкции внутри блока");
            ++m_pos;
        }
    }

    match(TokenType::RBrace);
    return true;
}

bool Parser::statement() {
    if (isTypeStart()){
        return declaration();
    }

    if (check(TokenType::KwVerny)) return returnStatement();
    if (check(TokenType::KwKormi)) return inputStatement();
    if (check(TokenType::KwVypluni)) return outputStatement();
    if (check(TokenType::KwMozhet)) return ifStatement();
    if (check(TokenType::KwPokaNeNadoelo)) return whileStatement();
    if (check(TokenType::KwKrutiBaraban)) return forStatement();
    if (match(TokenType::KwSvalivaem)) return expectSoft(TokenType::Semicolon, "';'");
    if (match(TokenType::KwGonimDalshe)) return expectSoft(TokenType::Semicolon, "';'");
    if (match(TokenType::KwTeleport)) {
        if (!expect(TokenType::Identifier, "метку после teleport")) return false;
        return expectSoft(TokenType::Semicolon, "';'");
    }
    if (match(TokenType::At)) {
        if (!expect(TokenType::Identifier, "имя метки")) return false;
        return expect(TokenType::Colon, "':'");
    }
    if (check(TokenType::Identifier)) return idStatement();

    addError("неизвестная инструкция");
    return false;
}

bool Parser::idStatement() {
    if (!expect(TokenType::Identifier, "идентификатор")){
        return false;
    }
    if (match(TokenType::Assign)) {
        if (!expression()){
            return false;
        }
        return expectSoft(TokenType::Semicolon, "';'");
    }
    if (match(TokenType::LParen)) {
        if (!check(TokenType::RParen) && !argumentList()) return false;
        if (!expectSoft(TokenType::RParen, "')'")) return false;
        return expectSoft(TokenType::Semicolon, "';'");
    }
    if (match(TokenType::LBracket)) {
        if (!expression()) return false;
        if (!expectSoft(TokenType::RBracket, "']'")) return false;
        if (!expect(TokenType::Assign, "'='")) return false;
        if (!expression()) return false;
        return expectSoft(TokenType::Semicolon, "';'");
    }
    addError("после идентификатора ожидались '=', '(' или '['");
    return false;
}

bool Parser::returnStatement() {
    match(TokenType::KwVerny);
    if (!check(TokenType::Semicolon) && !expression()) return false;
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::inputStatement() {
    match(TokenType::KwKormi);
    if (!expect(TokenType::ShiftIn, "'»'")) return false;
    if (!expect(TokenType::Identifier, "имя переменной после '»'")) return false;
    while (match(TokenType::ShiftIn)) {
        if (!expect(TokenType::Identifier, "имя переменной после '»'")){
            return false;
        }
    }
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::outputStatement() {
    match(TokenType::KwVypluni);
    if (!expect(TokenType::ShiftOut, "'«'")) return false;
    if (!expression()) return false;

    while (match(TokenType::ShiftOut)) {
        if (!expression()) return false;
    }
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::ifStatement() {
    match(TokenType::KwMozhet);
    if (!expect(TokenType::LParen, "'('")) return false;
    if (!expression()) return false;
    if (!expectSoft(TokenType::RParen, "')'")) return false;
    if (!block()) return false;

    if (match(TokenType::KwInache)) return block();
    return true;
}

bool Parser::whileStatement() {
    match(TokenType::KwPokaNeNadoelo);
    if (!expect(TokenType::LParen, "'('")) return false;
    if (!expression()) return false;
    if (!expectSoft(TokenType::RParen, "')'")) return false;
    return block();
}

bool Parser::forStatement() {
    match(TokenType::KwKrutiBaraban);
    if (!expect(TokenType::LParen, "'('")) return false;
    if (!check(TokenType::Semicolon) && !forInit()) return false;
    if (!expectSoft(TokenType::Semicolon, "первую ';' в заголовке цикла")) return false;
    if (!check(TokenType::Semicolon) && !expression()) return false;
    if (!expectSoft(TokenType::Semicolon, "вторую ';' в заголовке цикла")) return false;
    if (!check(TokenType::RParen) && !forUpdate()) return false;
    if (!expectSoft(TokenType::RParen, "')'")) return false;
    return block();
}

bool Parser::forInit() {
    if (isTypeStart() && !type()) return false;
    if (!expect(TokenType::Identifier, "переменную в инициализации цикла")) return false;
    if (match(TokenType::Assign)) return expression();
    return true;
}

bool Parser::forUpdate() {
    if (!expect(TokenType::Identifier, "переменную в обновлении цикла")) return false;
    if (!expect(TokenType::Assign, "'=' в обновлении цикла")) return false;
    return expression();
}

bool Parser::expression() {
    if (!logicalOr()){
        return false;
    }
    while (match(TokenType::Comma)) {
        if (!logicalOr()){
            return false;
        }
    }
    return true;
}

bool Parser::logicalOr() {
    if (!logicalAnd()){
        return false;
    }
    while (match(TokenType::KwIliKak)) {
        if (!logicalAnd()){
            return false;
        }
    }
    return true;
}

bool Parser::logicalAnd() {
    if (!compar()){
        return false;
    }
    while (match(TokenType::KwITochka)) {
        if (!compar()){
            return false;
        }
    }
    return true;
}

bool Parser::compar() {
    if (!add()){
        return false;
    }

    if (check(TokenType::Eq) ||
        check(TokenType::NotEq) ||
        check(TokenType::Less) ||
        check(TokenType::Greater) ||
        check(TokenType::LessEq) ||
        check(TokenType::GreaterEq)){
        ++m_pos;
        if (!add()){
            return false;
        }
    }
    return true;
}

bool Parser::add() {
    if (!mult()){
        return false;
    }
    while (check(TokenType::Plus) || check(TokenType::Minus)) {
        ++m_pos;
        if (!mult()){
            return false;
        }
    }
    return true;
}

bool Parser::mult() {
    if (!uno()){
        return false;
    }
    while (check(TokenType::Star) ||
           check(TokenType::Slash) ||
           check(TokenType::Percent)) {
        ++m_pos;
        if (!uno()){
            return false;
        }
    }
    return true;
}

bool Parser::uno() {
    if (match(TokenType::KwNeFakt) ||
        match(TokenType::Minus) ||
        match(TokenType::Plus)){
        return uno();
    }
    return simple();
}

bool Parser::simple() {
    if (match(TokenType::Identifier)) {
        if (match(TokenType::LBracket)) {
            if (!expression()){
                return false;
            }
            return expectSoft(TokenType::RBracket, "']'");
        }

        if (match(TokenType::LParen)) {
            if (!check(TokenType::RParen) && !argumentList()){
                return false;
            }
            return expectSoft(TokenType::RParen, "')'");
        }
        return true;
    }

    if (check(TokenType::IntLit) ||
        check(TokenType::DoubleLit) ||
        check(TokenType::BoolLit) ||
        check(TokenType::CharLit) ||
        check(TokenType::StringLit)) {
        ++m_pos;
        return true;
    }

    if (match(TokenType::LParen)) {
        if (!expression())
            return false;
        return expectSoft(TokenType::RParen, "')'");
    }

    addError("ожидался идентификатор, литерал или выражение в скобках");
    return false;
}

bool Parser::argumentList() {
    if (!logicalOr()){
        return false;
    }
    while (match(TokenType::Comma)) {
        if (!logicalOr()){
            return false;
        }
    }
    return true;
}

bool Parser::isStatementStart() const {
    return isTypeStart() ||
           check(TokenType::KwVerny) ||
           check(TokenType::KwKormi) ||
           check(TokenType::KwVypluni) ||
           check(TokenType::KwMozhet) ||
           check(TokenType::KwPokaNeNadoelo) ||
           check(TokenType::KwKrutiBaraban) ||
           check(TokenType::KwSvalivaem) ||
           check(TokenType::KwGonimDalshe) ||
           check(TokenType::KwTeleport) ||
           check(TokenType::At);
}

void Parser::syncStatement() {
    bool first = true;
    while (!check(TokenType::EndOfFile)) {
        if (check(TokenType::RBrace))
            return;
        if (!first && isStatementStart())
            return;
        first = false;

        if (match(TokenType::Semicolon))
            return;
        if (check(TokenType::LBrace)) {
            block();
            return;
        }
        ++m_pos;
    }
}

void Parser::syncTopLevel() {
    int depth = 0;
    bool first = true;
    while (!check(TokenType::EndOfFile)) {
        if (!first && depth == 0 && isTypeVoidStart())
            return;
        first = false;

        if (check(TokenType::LBrace)) {
            ++depth;
        } else if (check(TokenType::RBrace)) {
            if (depth > 0)
                --depth;
            ++m_pos;
            if (depth == 0)
                return;
            continue;
        } else if (check(TokenType::Semicolon) && depth == 0) {
            ++m_pos;
            return;
        }
        ++m_pos;
    }
}

} // namespace krz
