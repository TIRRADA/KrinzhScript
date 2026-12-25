#include "Parser.h"

namespace krz {

Parser::Parser(const std::vector<Token>& tokens)
    : m_tokens(tokens) {}

const Token& Parser::current() const {
    static const Token eofToken{TokenType::EndOfFile, "", 1, 1};
    if (m_pos < m_tokens.size()) {
        return m_tokens[m_pos];
    }
    return eofToken;
}

bool Parser::check(TokenType type) const {
    return current().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    if (m_pos < m_tokens.size()) {
        ++m_pos;
    }
    return true;
}

bool Parser::expect(TokenType type, const std::string& expected) {
    if (match(type)) {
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
    if (check(TokenType::EndOfFile)) {
        return "конец файла";
    }
    return "'" + current().text + "'";
}

void Parser::addError(const std::string& message) {
    if (m_pos == m_lastErrorPos) {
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
        if (check(TokenType::RBrace)) {
            return;
        }
        if (!first && isStatementStart()) {
            return;
        }
        first = false;

        if (match(TokenType::Semicolon)) {
            return;
        }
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
        if (!first && depth == 0 && isTypeVoidStart()) {
            return;
        }
        first = false;

        if (check(TokenType::LBrace)) {
            ++depth;
        } else if (check(TokenType::RBrace)) {
            if (depth > 0) {
                --depth;
            }
            ++m_pos;
            if (depth == 0) {
                return;
            }
            continue;
        } else if (check(TokenType::Semicolon) && depth == 0) {
            ++m_pos;
            return;
        }
        ++m_pos;
    }
}

bool Parser::parse() {
    m_sem.startFirstPass();
    parseOnce();

    m_sem.startSecondPass();
    const bool ok = parseOnce();
    m_sem.finish();
    return ok;
}

bool Parser::parseOnce() {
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
        m_sem.resetExpr();
        if (!startOfLine()) {
            syncTopLevel();
            if (m_pos == oldPos && !check(TokenType::EndOfFile)) {
                ++m_pos;
            }
        } else if (m_pos == oldPos) {
            addError("синтаксический анализатор не смог продолжить разбор");
            ++m_pos;
        }
    }
    return m_errors.empty();
}

bool Parser::startOfLine() {
    if (!typeVoid()) {
        return false;
    }
    const SemType declType = m_lastType;
    const Token nameTok = current();
    if (!expect(TokenType::Identifier, "идентификатор")) {
        return false;
    }
    return restOfLine(declType, nameTok);
}

bool Parser::restOfLine(const SemType& declType, const Token& nameTok) {
    if (match(TokenType::LParen)) {
        m_sem.beginFunction(nameTok, declType);
        bool ok = true;
        if (!check(TokenType::RParen) && !paramList()) {
            ok = false;
        }
        if (ok) {
            expectSoft(TokenType::RParen, "')'");
            m_sem.endHeader();
            ok = block(false);
        }
        m_sem.endFunction();
        return ok;
    }

    if (match(TokenType::Semicolon)) {
        m_sem.declareVariable(nameTok, declType);
        return true;
    }

    if (match(TokenType::Assign)) {
        const bool ok = expression();
        if (ok) {
            m_sem.checkInit(nameTok, declType);
        }
        m_sem.declareVariable(nameTok, declType);
        if (!ok) {
            return false;
        }
        return expectSoft(TokenType::Semicolon, "';'");
    }

    addError("после имени верхнеуровневой конструкции ожидались '(', ';' или '='");
    return false;
}

bool Parser::typeVoid() {
    if (match(TokenType::KwPustota)) {
        m_lastType = SemType{BaseType::Void, false};
        return true;
    }
    return type();
}

bool Parser::type() {
    if (match(TokenType::KwStaya)) {
        if (!expect(TokenType::Less, "'<'")) {
            return false;
        }
        if (!tp()) {
            return false;
        }
        const BaseType elem = m_lastType.base;
        if (!expect(TokenType::Greater, "'>'")) {
            return false;
        }
        m_lastType = SemType{elem, true};
        return true;
    }
    return tp();
}

bool Parser::tp() {
    if (match(TokenType::KwCeloe)) {
        m_lastType = SemType{BaseType::Int, false};
        return true;
    }
    if (match(TokenType::KwDrob)) {
        m_lastType = SemType{BaseType::Double, false};
        return true;
    }
    if (match(TokenType::KwVernoLi)) {
        m_lastType = SemType{BaseType::Bool, false};
        return true;
    }
    if (match(TokenType::KwBukva)) {
        m_lastType = SemType{BaseType::Char, false};
        return true;
    }
    if (match(TokenType::KwStroka)) {
        m_lastType = SemType{BaseType::String, false};
        return true;
    }

    addError("ожидался базовый тип данных");
    return false;
}

bool Parser::paramList() {
    if (!param()) {
        return false;
    }

    while (match(TokenType::Comma)) {
        if (!param()) {
            return false;
        }
    }
    return true;
}

bool Parser::param() {
    if (!type()) {
        return false;
    }
    const SemType paramType = m_lastType;
    const Token nameTok = current();
    if (!expect(TokenType::Identifier, "имя параметра")) {
        return false;
    }
    m_sem.addParam(nameTok, paramType);
    return true;
}

bool Parser::declaration() {
    if (!type()) {
        return false;
    }
    const SemType varType = m_lastType;
    const Token nameTok = current();
    if (!expect(TokenType::Identifier, "имя переменной")) {
        return false;
    }

    bool ok = true;
    if (match(TokenType::Assign)) {
        ok = expression();
        if (ok) {
            m_sem.checkInit(nameTok, varType);
        }
    }
    m_sem.declareVariable(nameTok, varType);
    if (!ok) {
        return false;
    }
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::block(bool newScope) {
    if (!expect(TokenType::LBrace, "'{'")) {
        return false;
    }
    if (newScope) {
        m_sem.enterScope();
    }

    while (!check(TokenType::RBrace)) {
        if (check(TokenType::EndOfFile)) {
            addError("блок не закрыт: ожидалась '}'");
            if (newScope) {
                m_sem.exitScope();
            }
            return false;
        }

        const std::size_t oldPos = m_pos;
        m_sem.resetExpr();
        if (!statement()) {
            syncStatement();
            if (m_pos == oldPos && !check(TokenType::RBrace) && !check(TokenType::EndOfFile)) {
                ++m_pos;
            }
        } else if (m_pos == oldPos) {
            addError("ошибка разбора инструкции внутри блока");
            ++m_pos;
        }
    }

    match(TokenType::RBrace);
    if (newScope) {
        m_sem.exitScope();
    }
    return true;
}

bool Parser::statement() {
    if (isTypeStart()) {
        return declaration();
    }

    if (check(TokenType::KwVerny)) {
        return returnStatement();
    }
    if (check(TokenType::KwKormi)) {
        return inputStatement();
    }
    if (check(TokenType::KwVypluni)) {
        return outputStatement();
    }
    if (check(TokenType::KwMozhet)) {
        return ifStatement();
    }
    if (check(TokenType::KwPokaNeNadoelo)) {
        return whileStatement();
    }
    if (check(TokenType::KwKrutiBaraban)) {
        return forStatement();
    }

    if (check(TokenType::KwSvalivaem) || check(TokenType::KwGonimDalshe)) {
        m_sem.checkLoopJump(current());
        ++m_pos;
        return expectSoft(TokenType::Semicolon, "';'");
    }

    if (match(TokenType::KwTeleport)) {
        const Token labelTok = current();
        if (!expect(TokenType::Identifier, "метку после teleport")) {
            return false;
        }
        m_sem.useLabel(labelTok);
        return expectSoft(TokenType::Semicolon, "';'");
    }

    if (match(TokenType::At)) {
        const Token labelTok = current();
        if (!expect(TokenType::Identifier, "имя метки")) {
            return false;
        }
        m_sem.declareLabel(labelTok);
        return expect(TokenType::Colon, "':'");
    }

    if (check(TokenType::Identifier)) {
        return idStatement();
    }

    addError("неизвестная инструкция");
    return false;
}

bool Parser::idStatement() {
    const Token nameTok = current();
    if (!expect(TokenType::Identifier, "идентификатор")) {
        return false;
    }

    if (match(TokenType::Assign)) {
        if (!expression()) {
            return false;
        }
        m_sem.assignVariable(nameTok);
        return expectSoft(TokenType::Semicolon, "';'");
    }

    if (match(TokenType::LParen)) {
        const std::size_t base = m_sem.exprDepth();
        if (!check(TokenType::RParen) && !argumentList()) {
            return false;
        }
        expectSoft(TokenType::RParen, "')'");
        m_sem.callOp(nameTok, base);
        m_sem.discard();
        return expectSoft(TokenType::Semicolon, "';'");
    }

    if (match(TokenType::LBracket)) {
        if (!expression()) {
            return false;
        }
        expectSoft(TokenType::RBracket, "']'");
        if (!expect(TokenType::Assign, "'='")) {
            return false;
        }
        if (!expression()) {
            return false;
        }
        m_sem.assignIndexed(nameTok);
        return expectSoft(TokenType::Semicolon, "';'");
    }

    addError("после идентификатора ожидались '=', '(' или '['");
    return false;
}

bool Parser::returnStatement() {
    const Token retTok = current();
    match(TokenType::KwVerny);

    bool hasValue = false;
    if (!check(TokenType::Semicolon)) {
        if (!expression()) {
            return false;
        }
        hasValue = true;
    }
    m_sem.returnStatement(retTok, hasValue);
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::inputStatement() {
    match(TokenType::KwKormi);
    if (!expect(TokenType::ShiftIn, "'»'")) {
        return false;
    }

    Token nameTok = current();
    if (!expect(TokenType::Identifier, "имя переменной после '»'")) {
        return false;
    }
    m_sem.inputVariable(nameTok);

    while (match(TokenType::ShiftIn)) {
        nameTok = current();
        if (!expect(TokenType::Identifier, "имя переменной после '»'")) {
            return false;
        }
        m_sem.inputVariable(nameTok);
    }
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::outputStatement() {
    match(TokenType::KwVypluni);
    if (!expect(TokenType::ShiftOut, "'«'")) {
        return false;
    }

    Token startTok = current();
    if (!expression()) {
        return false;
    }
    m_sem.outputValue(startTok);

    while (match(TokenType::ShiftOut)) {
        startTok = current();
        if (!expression()) {
            return false;
        }
        m_sem.outputValue(startTok);
    }
    return expectSoft(TokenType::Semicolon, "';'");
}

bool Parser::ifStatement() {
    const Token kwTok = current();
    match(TokenType::KwMozhet);
    if (!expect(TokenType::LParen, "'('")) {
        return false;
    }
    if (!expression()) {
        return false;
    }
    m_sem.checkCondition(kwTok);
    expectSoft(TokenType::RParen, "')'");
    if (!block()) {
        return false;
    }

    if (match(TokenType::KwInache)) {
        return block();
    }
    return true;
}

bool Parser::whileStatement() {
    const Token kwTok = current();
    match(TokenType::KwPokaNeNadoelo);
    if (!expect(TokenType::LParen, "'('")) {
        return false;
    }
    if (!expression()) {
        return false;
    }
    m_sem.checkCondition(kwTok);
    expectSoft(TokenType::RParen, "')'");

    m_sem.enterLoop();
    const bool ok = block();
    m_sem.exitLoop();
    return ok;
}

bool Parser::forStatement() {
    m_sem.enterScope();
    const bool ok = forStatementImpl();
    m_sem.exitScope();
    return ok;
}

bool Parser::forStatementImpl() {
    const Token kwTok = current();
    match(TokenType::KwKrutiBaraban);
    if (!expect(TokenType::LParen, "'('")) {
        return false;
    }
    if (!check(TokenType::Semicolon) && !forInit()) {
        return false;
    }
    expectSoft(TokenType::Semicolon, "';' после инициализации цикла");

    if (!check(TokenType::Semicolon)) {
        if (!expression()) {
            return false;
        }
        m_sem.checkCondition(kwTok);
    }
    expectSoft(TokenType::Semicolon, "';' после условия цикла");

    if (!check(TokenType::RParen) && !forUpdate()) {
        return false;
    }
    expectSoft(TokenType::RParen, "')'");

    m_sem.enterLoop();
    const bool ok = block();
    m_sem.exitLoop();
    return ok;
}

bool Parser::forInit() {
    bool hasType = false;
    SemType varType;
    if (isTypeStart()) {
        if (!type()) {
            return false;
        }
        hasType = true;
        varType = m_lastType;
    }

    const Token nameTok = current();
    if (!expect(TokenType::Identifier, "переменную в инициализации цикла")) {
        return false;
    }

    bool ok = true;
    if (match(TokenType::Assign)) {
        ok = expression();
        if (ok) {
            if (hasType) {
                m_sem.checkInit(nameTok, varType);
            }
            else {
                m_sem.assignVariable(nameTok);
            }
        }
    }
    else if (!hasType) {
        m_sem.pushVariable(nameTok);
        m_sem.discard();
    }

    if (hasType) {
        m_sem.declareVariable(nameTok, varType);
    }
    return ok;
}

bool Parser::forUpdate() {
    const Token nameTok = current();
    if (!expect(TokenType::Identifier, "переменную в обновлении цикла")) {
        return false;
    }
    if (!expect(TokenType::Assign, "'=' в обновлении цикла")) {
        return false;
    }
    if (!expression()) {
        return false;
    }
    m_sem.assignVariable(nameTok);
    return true;
}

bool Parser::expression() {
    if (!logicalOr()) {
        return false;
    }
    while (match(TokenType::Comma)) {
        if (!logicalOr()) {
            return false;
        }
        m_sem.commaOp();
    }
    return true;
}

bool Parser::logicalOr() {
    if (!logicalAnd()) {
        return false;
    }
    while (check(TokenType::KwIliKak)) {
        const Token opTok = current();
        ++m_pos;
        if (!logicalAnd()) {
            return false;
        }
        m_sem.binaryOp(opTok);
    }
    return true;
}

bool Parser::logicalAnd() {
    if (!compar()) {
        return false;
    }
    while (check(TokenType::KwITochka)) {
        const Token opTok = current();
        ++m_pos;
        if (!compar()) {
            return false;
        }
        m_sem.binaryOp(opTok);
    }
    return true;
}

bool Parser::compar() {
    if (!add()) {
        return false;
    }

    if (check(TokenType::Eq) ||
        check(TokenType::NotEq) ||
        check(TokenType::Less) ||
        check(TokenType::Greater) ||
        check(TokenType::LessEq) ||
        check(TokenType::GreaterEq)) {
        const Token opTok = current();
        ++m_pos;
        if (!add()) {
            return false;
        }
        m_sem.binaryOp(opTok);
    }
    return true;
}

bool Parser::add() {
    if (!mult()) {
        return false;
    }
    while (check(TokenType::Plus) || check(TokenType::Minus)) {
        const Token opTok = current();
        ++m_pos;
        if (!mult()) {
            return false;
        }
        m_sem.binaryOp(opTok);
    }
    return true;
}

bool Parser::mult() {
    if (!uno()) {
        return false;
    }
    while (check(TokenType::Star) ||
           check(TokenType::Slash) ||
           check(TokenType::Percent)) {
        const Token opTok = current();
        ++m_pos;
        if (!uno()) {
            return false;
        }
        m_sem.binaryOp(opTok);
    }
    return true;
}

bool Parser::uno() {
    if (check(TokenType::KwNeFakt) ||
        check(TokenType::Minus) ||
        check(TokenType::Plus)) {
        const Token opTok = current();
        ++m_pos;
        if (!uno()) {
            return false;
        }
        m_sem.unaryOp(opTok);
        return true;
    }
    return simple();
}

bool Parser::simple() {
    if (check(TokenType::Identifier)) {
        const Token idTok = current();
        ++m_pos;

        if (match(TokenType::LBracket)) {
            if (!expression()) {
                return false;
            }
            expectSoft(TokenType::RBracket, "']'");
            m_sem.indexOp(idTok);
            return true;
        }

        if (match(TokenType::LParen)) {
            const std::size_t base = m_sem.exprDepth();
            if (!check(TokenType::RParen) && !argumentList()) {
                return false;
            }
            expectSoft(TokenType::RParen, "')'");
            m_sem.callOp(idTok, base);
            return true;
        }

        m_sem.pushVariable(idTok);
        return true;
    }

    if (check(TokenType::IntLit) ||
        check(TokenType::DoubleLit) ||
        check(TokenType::BoolLit) ||
        check(TokenType::CharLit) ||
        check(TokenType::StringLit)) {
        m_sem.pushLiteral(current().type);
        ++m_pos;
        return true;
    }

    if (match(TokenType::LParen)) {
        if (!expression()) {
            return false;
        }
        return expectSoft(TokenType::RParen, "')'");
    }

    addError("ожидался идентификатор, литерал или выражение в скобках");
    return false;
}

bool Parser::argumentList() {
    if (!logicalOr()) {
        return false;
    }
    while (match(TokenType::Comma)) {
        if (!logicalOr()) {
            return false;
        }
    }
    return true;
}

} // namespace krz
