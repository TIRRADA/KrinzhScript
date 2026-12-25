#pragma once

#include "token.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace krz {

enum class BaseType {
    Error, Void, Int, Double, Bool, Char, String
};

struct SemType {
    BaseType base = BaseType::Error;
    bool container = false;
    bool isError() const { return base == BaseType::Error; }
    bool isVoid() const { return base == BaseType::Void && !container; }
    bool isNumeric() const {
        return !container && (base == BaseType::Int || base == BaseType::Double || base == BaseType::Char);
    }
    bool isIntegral() const {
        return !container && (base == BaseType::Int || base == BaseType::Char);
    }
    bool operator==(const SemType &o) const { return base == o.base && container == o.container; }
    bool operator!=(const SemType &o) const { return !(*this == o); }

    std::string name() const;
};

struct FuncSig {
    SemType ret;
    std::vector<SemType> params;
    Token nameTok{TokenType::Unknown, "", 0, 0};
};

class Semantic {
public:
    //проходы
    Semantic();
    void startFirstPass();
    void startSecondPass();
    void finish();
    const std::vector<std::string> &errors() const { return m_errors; }
    //функции
    void beginFunction(const Token &name, SemType ret);
    void addParam(const Token &name, SemType type);
    void endHeader();
    void endFunction();
    //области видимости и переменные
    void enterScope();
    void exitScope();
    void declareVariable(const Token &name, SemType type);
    //типы выражения
    void resetExpr() { m_stack.clear(); }
    std::size_t exprDepth() const { return m_stack.size(); }
    void pushLiteral(TokenType literal);
    void pushVariable(const Token &name);
    void indexOp(const Token &name);
    void callOp(const Token &name, std::size_t argsBase);
    void unaryOp(const Token &op);
    void binaryOp(const Token &op);
    void commaOp();
    void discard();
    //значения выражения
    void checkCondition(const Token &at);
    void checkInit(const Token &name, SemType varType);
    void assignVariable(const Token &name);
    void assignIndexed(const Token &name);
    void inputVariable(const Token &name);
    void outputValue(const Token &at);
    void returnStatement(const Token &at, bool hasValue);
    //циклы и метки
    void enterLoop();
    void exitLoop();
    void checkLoopJump(const Token &keyword);
    void declareLabel(const Token &name);
    void useLabel(const Token &name);

private:
    void push(SemType t) { m_stack.push_back(t); }
    SemType pop();
    void error(const Token &at, const std::string &message);
    static std::string where(const Token &at);
    bool lookupVariable(const std::string &name, SemType &out) const;
    void reportNotVariable(const Token &name);
    SemType binaryResult(const Token &op, SemType l, SemType r);
    static bool assignable(SemType to, SemType from);
    void resetFunctionState();

    struct Item {
        int line;
        int column;
        std::string text;
    };

    int m_pass = 2;
    std::vector<Item> m_items;
    std::vector<Item> m_declItems;
    std::vector<std::string> m_errors;
    std::vector<std::map<std::string, SemType>> m_scopes;
    std::map<std::string, FuncSig> m_functions;
    std::vector<SemType> m_stack;

    bool m_inFunction = false;
    Token m_funcName{TokenType::Unknown, "", 0, 0};
    SemType m_funcRet;
    FuncSig m_pendingSig;
    bool m_sawValueReturn = false;
    int m_loopDepth = 0;
    std::map<std::string, Token> m_labels;
    std::vector<Token> m_gotos;
};

} // namespace krz
