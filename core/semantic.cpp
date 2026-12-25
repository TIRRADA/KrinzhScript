#include "semantic.h"

#include <algorithm>
#include <climits>

namespace krz {

namespace {

const SemType kInt{BaseType::Int, false};
const SemType kDouble{BaseType::Double, false};
const SemType kBool{BaseType::Bool, false};
const SemType kChar{BaseType::Char, false};
const SemType kString{BaseType::String, false};

std::string quoted(const std::string &s){
    return "'" + s + "'";
}

bool isComparison(TokenType t){
    return t == TokenType::Less ||
           t == TokenType::Greater ||
           t == TokenType::LessEq ||
           t == TokenType::GreaterEq ||
           t == TokenType::Eq ||
           t == TokenType::NotEq ||
           t == TokenType::KwITochka ||
           t == TokenType::KwIliKak;
}

} // namespace

std::string SemType::name() const {
    std::string b;
    switch (base) {
    case BaseType::Error: b = "?";
        break;
    case BaseType::Void: b = "pustota";
        break;
    case BaseType::Int: b = "celoe";
        break;
    case BaseType::Double: b = "drob";
        break;
    case BaseType::Bool: b = "verno_li";
        break;
    case BaseType::Char: b = "bukva";
        break;
    case BaseType::String: b = "stroka";
        break;
    }
    if (container) {
        return "staya<" + b + ">";
    }
    return b;
}

Semantic::Semantic() {
    m_scopes.assign(1, std::map<std::string, SemType>{});
}

void Semantic::resetFunctionState() {
    m_inFunction = false;
    m_sawValueReturn = false;
    m_loopDepth = 0;
    m_labels.clear();
    m_gotos.clear();
    m_stack.clear();
}

void Semantic::startFirstPass() {
    m_pass = 1;
    m_errors.clear();
    m_items.clear();
    m_declItems.clear();
    m_functions.clear();
    m_scopes.assign(1, std::map<std::string, SemType>{});
    resetFunctionState();
}

void Semantic::startSecondPass() {
    m_pass = 2;
    m_errors.clear();
    m_items = m_declItems;
    m_scopes.assign(1, std::map<std::string, SemType>{});
    resetFunctionState();
}

void Semantic::finish() {
    if (m_pass != 2) {
        return;
    }
    auto it = m_functions.find("glavnoe");
    if (it == m_functions.end()) {
        m_items.push_back({INT_MAX, 0, "в программе нет функции glavnoe()"});
    }
    else {
        const FuncSig &sig = it->second;
        if (!sig.params.empty()) {
            error(sig.nameTok, "функция main не должна иметь параметров");
        }
        if (sig.ret != SemType{BaseType::Void, false} && sig.ret != kInt) {
            error(sig.nameTok, "функция main должна иметь тип pustota или celoe");
        }
    }

    std::stable_sort(m_items.begin(), m_items.end(), [](const Item &a, const Item &b) {
        if (a.line != b.line) {
            return a.line < b.line;
        }
        return a.column < b.column;
    });
    m_errors.clear();
    for (const Item &item : m_items) {
        m_errors.push_back(item.text);
    }
}

SemType Semantic::pop() {
    if (m_stack.empty()) {
        return SemType{};
    }
    SemType t = m_stack.back();
    m_stack.pop_back();
    return t;
}

std::string Semantic::where(const Token &at) {
    return "строка " + std::to_string(at.line) + ", столбец " + std::to_string(at.column);
}

void Semantic::error(const Token &at, const std::string &message) {
    m_items.push_back({at.line, at.column, where(at) + ": " + message});
}

bool Semantic::lookupVariable(const std::string &name, SemType &out) const {
    for (auto it = m_scopes.rbegin(); it != m_scopes.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            out = found->second;
            return true;
        }
    }
    return false;
}

void Semantic::reportNotVariable(const Token &name) {
    if (m_functions.count(name.text)) {
        error(name, quoted(name.text) + " является функцией, а не переменной");
    }
    else {
        error(name, "переменная " + quoted(name.text) + " не объявлена");
    }
}

bool Semantic::assignable(SemType to, SemType from) {
    if (to.isError() || from.isError()) {
        return true;
    }
    if (to.isVoid() || from.isVoid()) {
        return false;
    }
    if (to == from) {
        return true;
    }
    if (to.container || from.container) {
        return false;
    }
    if (to.base == BaseType::Double && (from.base == BaseType::Int || from.base == BaseType::Char)) {
        return true;
    }
    if (to.base == BaseType::Int && from.base == BaseType::Char) {
        return true;
    }
    return false;
}

void Semantic::beginFunction(const Token &name, SemType ret) {
    resetFunctionState();
    m_inFunction = true;
    m_funcName = name;
    m_funcRet = ret;
    m_pendingSig = FuncSig{};
    m_pendingSig.ret = ret;
    m_pendingSig.nameTok = name;
    enterScope();
}

void Semantic::addParam(const Token &name, SemType type) {
    declareVariable(name, type);
    m_pendingSig.params.push_back(type);
}

void Semantic::endHeader() {
    if (m_pass != 1) {
        return;
    }
    auto it = m_functions.find(m_funcName.text);
    if (it != m_functions.end()) {
        m_declItems.push_back({
            m_funcName.line, m_funcName.column, where(m_funcName) + ": функция " + quoted(m_funcName.text) + " уже объявлена (строка " + std::to_string(it->second.nameTok.line) + ")"
        });
        return;
    }
    m_functions[m_funcName.text] = m_pendingSig;
}

void Semantic::endFunction() {
    for (const Token &g : m_gotos) {
        if (!m_labels.count(g.text)) {
            error(g, "метка " + quoted(g.text) + " не объявлена в функции " + quoted(m_funcName.text));
        }
    }
    if (m_inFunction && !m_funcRet.isVoid() && !m_sawValueReturn) {
        error(m_funcName, "в функции " + quoted(m_funcName.text) + " типа " + m_funcRet.name() + " нет ни одной инструкции verny со значением");
    }
    if (m_scopes.size() > 1) {
        m_scopes.resize(1);
    }
    resetFunctionState();
}

void Semantic::enterScope() {
    m_scopes.emplace_back();
}

void Semantic::exitScope() {
    if (m_scopes.size() > 1) {
        m_scopes.pop_back();
    }
}

void Semantic::declareVariable(const Token &name, SemType type) {
    if (type.isVoid()) {
        error(name, "переменная " + quoted(name.text) + " не может иметь тип pustota");
        return;
    }
    auto &scope = m_scopes.back();
    if (scope.count(name.text)) {
        error(name, "повторное объявление " + quoted(name.text) + " в этой области видимости");
        return;
    }
    if (m_scopes.size() == 1 && m_functions.count(name.text)) {
        error(name, "имя " + quoted(name.text) + " уже занято функцией");
        return;
    }
    scope[name.text] = type;
}

void Semantic::pushLiteral(TokenType literal) {
    switch (literal) {
    case TokenType::IntLit: push(kInt);
        break;
    case TokenType::DoubleLit: push(kDouble);
        break;
    case TokenType::BoolLit: push(kBool);
        break;
    case TokenType::CharLit: push(kChar);
        break;
    case TokenType::StringLit: push(kString);
        break;
    default: push(SemType{});
        break;
    }
}

void Semantic::pushVariable(const Token &name) {
    SemType t;
    if (lookupVariable(name.text, t)) {
        push(t);
        return;
    }
    reportNotVariable(name);
    push(SemType{});
}

void Semantic::indexOp(const Token &name) {
    const SemType idx = pop();
    SemType base;
    if (!lookupVariable(name.text, base)) {
        reportNotVariable(name);
        push(SemType{});
        return;
    }
    if (!idx.isError() && idx != kInt) {
        error(name, "индекс для " + quoted(name.text) + " должен быть типа celoe, получен " + idx.name());
    }
    if (base.isError()) {
        push(SemType{});
    }
    else if (base.container) {
        push(SemType{base.base, false});
    }
    else if (base == kString) {
        push(kChar);
    }
    else {
        error(name, quoted(name.text) + " имеет тип " + base.name() + " и не поддерживает индексацию");
        push(SemType{});
    }
}

void Semantic::callOp(const Token &name, std::size_t argsBase) {
    std::vector<SemType> args;
    while (m_stack.size() > argsBase) {
        args.insert(args.begin(), pop());
    }

    auto it = m_functions.find(name.text);
    if (it == m_functions.end()) {
        SemType v;
        if (lookupVariable(name.text, v)) {
            error(name, quoted(name.text) + " не является функцией");
        }
        else {
            error(name, "функция " + quoted(name.text) + " не объявлена");
        }
        push(SemType{});
        return;
    }

    const FuncSig &sig = it->second;
    if (args.size() != sig.params.size()) {
        error(name, "функция " + quoted(name.text) + " принимает аргументов: " +     std::to_string(sig.params.size()) + ", передано: " + std::to_string(args.size()));
    }
    else {
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!assignable(sig.params[i], args[i])) {
                error(name, "аргумент " + std::to_string(i + 1) + " функции " + quoted(name.text) + ": ожидался " + sig.params[i].name() + ", получен " + args[i].name());
            }
        }
    }
    push(sig.ret);
}

void Semantic::unaryOp(const Token &op) {
    const SemType t = pop();
    if (op.type == TokenType::KwNeFakt) {
        if (!t.isError() && t != kBool) {
            error(op, "операция 'ne_fakt' неприменима к типу " + t.name() + " (нужен verno_li)");
        }
        push(kBool);
        return;
    }
    if (t.isError()) {
        push(t);
        return;
    }
    if (!t.isNumeric()) {
        error(op, "унарная операция '" + op.text + "' неприменима к типу " + t.name());
        push(SemType{});
        return;
    }
    push(t.base == BaseType::Char ? kInt : t);
}

SemType Semantic::binaryResult(const Token &op, SemType l, SemType r) {
    if (l.isError() || r.isError()) {
        return isComparison(op.type) ? kBool : SemType{};
    }
    if (l.isVoid() || r.isVoid()) {
        error(op, "операция '" + op.text + "' неприменима к значению типа pustota (функция ничего не возвращает)");
        return SemType{};
    }

    switch (op.type) {
    case TokenType::Plus:
        if (l == kString && (r == kString || r == kChar)) {
            return kString;
        }
        if (l == kChar && r == kString) {
            return kString;
        }
        [[fallthrough]];
    case TokenType::Minus:
    case TokenType::Star:
    case TokenType::Slash:
        if (l.isNumeric() && r.isNumeric()) {
            return (l.base == BaseType::Double || r.base == BaseType::Double) ? kDouble : kInt;
        }
        break;
    case TokenType::Percent:
        if (l.isIntegral() && r.isIntegral()) {
            return kInt;
        }
        break;
    case TokenType::Less:
    case TokenType::Greater:
    case TokenType::LessEq:
    case TokenType::GreaterEq:
        if (l.isNumeric() && r.isNumeric()) {
            return kBool;
        }
        if (l == kString && r == kString) {
            return kBool;
        }
        break;
    case TokenType::Eq:
    case TokenType::NotEq:
        if (l.isNumeric() && r.isNumeric()) {
            return kBool;
        }
        if (l == r && !l.container) {
            return kBool;
        }
        break;
    case TokenType::KwITochka:
    case TokenType::KwIliKak:
        if (l == kBool && r == kBool) {
            return kBool;
        }
        break;
    default:
        break;
    }

    error(op, "операция '" + op.text + "' неприменима к типам " + l.name() + " и " + r.name());
    return isComparison(op.type) ? kBool : SemType{};
}

void Semantic::binaryOp(const Token &op) {
    const SemType r = pop();
    const SemType l = pop();
    push(binaryResult(op, l, r));
}

void Semantic::commaOp() {
    const SemType r = pop();
    pop();
    push(r);
}

void Semantic::discard() {
    pop();
}

void Semantic::checkCondition(const Token &at) {
    const SemType t = pop();
    if (!t.isError() && t != kBool) {
        error(at, "условие должно иметь тип verno_li, получен " + t.name());
    }
}

void Semantic::checkInit(const Token &name, SemType varType) {
    const SemType t = pop();
    if (varType.isVoid()) {
        return;
    }
    if (!assignable(varType, t)) {
        error(name, "нельзя инициализировать " + quoted(name.text) + " типа " + varType.name() + " значением типа " + t.name());
    }
}

void Semantic::assignVariable(const Token &name) {
    const SemType v = pop();
    SemType t;
    if (!lookupVariable(name.text, t)) {
        reportNotVariable(name);
        return;
    }
    if (!assignable(t, v)) {
        error(name, "нельзя присвоить значение типа " + v.name() + " переменной " + quoted(name.text) + " типа " + t.name());
    }
}

void Semantic::assignIndexed(const Token &name) {
    const SemType v = pop();
    const SemType idx = pop();
    SemType base;
    if (!lookupVariable(name.text, base)) {
        reportNotVariable(name);
        return;
    }
    if (!idx.isError() && idx != kInt) {
        error(name, "индекс для " + quoted(name.text) + " должен быть типа celoe, получен " + idx.name());
    }
    if (base.isError()) {
        return;
    }
    SemType elem;
    if (base.container) {
        elem = SemType{base.base, false};
    }
    else if (base == kString) {
        elem = kChar;
    }
    else {
        error(name, quoted(name.text) + " имеет тип " + base.name() + " и не поддерживает индексацию");
        return;
    }
    if (!assignable(elem, v)) {
        error(name, "нельзя присвоить значение типа " + v.name() + " элементу " + quoted(name.text) + " типа " + elem.name());
    }
}

void Semantic::inputVariable(const Token &name) {
    SemType t;
    if (!lookupVariable(name.text, t)) {
        reportNotVariable(name);
        return;
    }
    if (t.container) {
        error(name, "нельзя вводить контейнер " + quoted(name.text) + " целиком");
    }
}

void Semantic::outputValue(const Token &at) {
    const SemType t = pop();
    if (t.isVoid()) {
        error(at, "нельзя вывести значение типа pustota (функция ничего не возвращает)");
    } else if (t.container) {
        error(at, "нельзя вывести контейнер " + t.name() + " целиком");
    }
}

void Semantic::returnStatement(const Token &at, bool hasValue) {
    SemType v;
    if (hasValue) {
        v = pop();
    }
    if (!m_inFunction) {
        return;
    }
    if (m_funcRet.isVoid()) {
        if (hasValue) {
            error(at, "функция " + quoted(m_funcName.text) + " имеет тип pustota, verny не должен возвращать значение");
        }
        return;
    }
    if (!hasValue) {
        error(at, "функция " + quoted(m_funcName.text) + " должна вернуть значение типа " + m_funcRet.name());
        m_sawValueReturn = true;
        return;
    }
    m_sawValueReturn = true;
    if (!assignable(m_funcRet, v)) {
        error(at, "функция " + quoted(m_funcName.text) + " возвращает " + m_funcRet.name() + ", а в verny значение типа " + v.name());
    }
}

void Semantic::enterLoop() {
    ++m_loopDepth;
}

void Semantic::exitLoop() {
    if (m_loopDepth > 0) {
        --m_loopDepth;
    }
}

void Semantic::checkLoopJump(const Token &keyword) {
    if (m_loopDepth == 0) {
        error(keyword, "'" + keyword.text + "' можно использовать только внутри цикла");
    }
}

void Semantic::declareLabel(const Token &name) {
    auto it = m_labels.find(name.text);
    if (it != m_labels.end()) {
        error(name, "метка " + quoted(name.text) + " уже объявлена (строка " + std::to_string(it->second.line) + ")");
        return;
    }
    m_labels[name.text] = name;
}

void Semantic::useLabel(const Token &name) {
    m_gotos.push_back(name);
}

} // namespace krz
