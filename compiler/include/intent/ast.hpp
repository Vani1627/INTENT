#pragma once

#include "token.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace intent {

enum class ValueType {
    Number,
    String,
    Boolean,
    NumberArray
};

struct Value {
    ValueType type;
    double number = 0;
    std::string text;
    bool boolean = false;
    std::vector<double> numbers;

    static Value num(double n) {
        Value v;
        v.type = ValueType::Number;
        v.number = n;
        return v;
    }

    static Value str(std::string s) {
        Value v;
        v.type = ValueType::String;
        v.text = std::move(s);
        return v;
    }

    static Value arr(std::vector<double> a) {
        Value v;
        v.type = ValueType::NumberArray;
        v.numbers = std::move(a);
        return v;
    }

    static Value boo(bool b) {
        Value v;
        v.type = ValueType::Boolean;
        v.boolean = b;
        return v;
    }
};

struct Expr {
    virtual ~Expr() = default;
};

struct LiteralExpr : Expr {
    Value value;
    explicit LiteralExpr(Value v) : value(std::move(v)) {}
};

struct VariableExpr : Expr {
    std::string name;
    explicit VariableExpr(std::string n) : name(std::move(n)) {}
};

struct ArrayExpr : Expr {
    std::vector<std::unique_ptr<Expr>> elements;
    explicit ArrayExpr(std::vector<std::unique_ptr<Expr>> e)
        : elements(std::move(e)) {}
};

struct IndexExpr : Expr {
    std::string name;
    std::unique_ptr<Expr> index;
    IndexExpr(std::string n, std::unique_ptr<Expr> i)
        : name(std::move(n)), index(std::move(i)) {}
};

struct UnaryExpr : Expr {
    TokenType op;
    std::unique_ptr<Expr> rhs;
    UnaryExpr(TokenType o, std::unique_ptr<Expr> r)
        : op(o), rhs(std::move(r)) {}
};

struct BinaryExpr : Expr {
    std::unique_ptr<Expr> lhs;
    std::unique_ptr<Expr> rhs;
    TokenType op;
    BinaryExpr(std::unique_ptr<Expr> l, TokenType o, std::unique_ptr<Expr> r)
        : lhs(std::move(l)), rhs(std::move(r)), op(o) {}
};

struct CallExpr : Expr {
    std::string name;
    std::vector<std::unique_ptr<Expr>> arguments;
    CallExpr(std::string n, std::vector<std::unique_ptr<Expr>> a)
        : name(std::move(n)), arguments(std::move(a)) {}
};

struct Stmt {
    int line = 0;
    virtual ~Stmt() = default;
};

struct ShowStmt : Stmt {
    std::unique_ptr<Expr> expr;
    explicit ShowStmt(std::unique_ptr<Expr> e) : expr(std::move(e)) {}
};

struct DeclareStmt : Stmt {
    std::string name;
    ValueType type;
    std::unique_ptr<Expr> expr;
    DeclareStmt(std::string n, ValueType t, std::unique_ptr<Expr> e)
        : name(std::move(n)), type(t), expr(std::move(e)) {}
};

struct AssignStmt : Stmt {
    std::string name;
    std::unique_ptr<Expr> expr;
    AssignStmt(std::string n, std::unique_ptr<Expr> e)
        : name(std::move(n)), expr(std::move(e)) {}
};

struct ArrayAssignStmt : Stmt {
    std::string name;
    std::unique_ptr<Expr> index;
    std::unique_ptr<Expr> value;
    ArrayAssignStmt(std::string n, std::unique_ptr<Expr> i,
                    std::unique_ptr<Expr> v)
        : name(std::move(n)), index(std::move(i)), value(std::move(v)) {}
};

struct IfStmt : Stmt {
    std::unique_ptr<Expr> condition;
    std::vector<std::unique_ptr<Stmt>> yes;
    std::vector<std::unique_ptr<Stmt>> no;
    IfStmt(std::unique_ptr<Expr> c, std::vector<std::unique_ptr<Stmt>> a,
           std::vector<std::unique_ptr<Stmt>> b)
        : condition(std::move(c)), yes(std::move(a)), no(std::move(b)) {}
};

struct WhileStmt : Stmt {
    std::unique_ptr<Expr> condition;
    std::vector<std::unique_ptr<Stmt>> body;
    WhileStmt(std::unique_ptr<Expr> c, std::vector<std::unique_ptr<Stmt>> b)
        : condition(std::move(c)), body(std::move(b)) {}
};

struct LoopControlStmt : Stmt {
    bool isBreak;
    explicit LoopControlStmt(bool b) : isBreak(b) {}
};

struct ImportStmt : Stmt {
    std::string path;
    explicit ImportStmt(std::string p) : path(std::move(p)) {}
};

struct ReturnStmt : Stmt {
    std::unique_ptr<Expr> expr;
    explicit ReturnStmt(std::unique_ptr<Expr> e) : expr(std::move(e)) {}
};

struct FunctionStmt : Stmt {
    std::string name;
    std::vector<std::pair<std::string, ValueType>> parameters;
    std::vector<std::unique_ptr<Stmt>> body;
    FunctionStmt(std::string n, std::vector<std::pair<std::string, ValueType>> p,
                 std::vector<std::unique_ptr<Stmt>> b)
        : name(std::move(n)), parameters(std::move(p)), body(std::move(b)) {}
};

}
