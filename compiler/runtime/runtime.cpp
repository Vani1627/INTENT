#include "intent/runtime.hpp"

#include "intent/lexer.hpp"
#include "intent/parser.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace intent {
using namespace std;

class Runtime {
    struct Variable {
        ValueType declared;
        Value value;
    };

    vector<unordered_map<string, Variable>> scopes{1};
    unordered_map<string, FunctionStmt*> functions;
    filesystem::path currentFile;
    unordered_set<string> loadedModules;
    vector<unique_ptr<vector<unique_ptr<Stmt>>>> retainedModules;

    struct ReturnSignal { Value value; };
    struct BreakSignal {};
    struct ContinueSignal {};

    FunctionStmt* findFunction(const string& name) {
        auto found = functions.find(name);
        return found == functions.end() ? nullptr : found->second;
    }

    Variable* find(const string& name) {
        for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
            auto found = scope->find(name);
            if (found != scope->end())
                return &found->second;
        }
        return nullptr;
    }

    static size_t checkedArrayIndex(const Value& index, size_t length) {
        if (index.type != ValueType::Number)
            throw runtime_error("Array index must be a number");
        if (!isfinite(index.number) || index.number < 0 ||
            floor(index.number) != index.number ||
            index.number >= static_cast<double>(length))
            throw runtime_error("Array index out of bounds");
        return static_cast<size_t>(index.number);
    }

    filesystem::path resolvePath(const string& path) const {
        filesystem::path requested(path);
        vector<filesystem::path> candidates;
        if (requested.is_absolute()) {
            candidates.push_back(requested);
        } else {
            candidates.push_back(currentFile.parent_path() / requested);
            candidates.push_back(filesystem::current_path() / requested);
            candidates.push_back(filesystem::current_path() / "stdlib" / requested);
            candidates.push_back(currentFile.parent_path() / "stdlib" / requested);
        }
        for (const auto& candidate : candidates) {
            error_code ec;
            if (filesystem::is_regular_file(candidate, ec))
                return filesystem::weakly_canonical(candidate, ec);
        }
        throw runtime_error("Unable to resolve file: " + path);
    }

    Value evalBuiltin(const CallExpr* call) {
        vector<Value> args;
        args.reserve(call->arguments.size());
        for (const auto& arg : call->arguments)
            args.push_back(eval(arg.get()));

        auto requireCount = [&](size_t count) {
            if (args.size() != count)
                throw runtime_error(call->name + "() expects " +
                                    to_string(count) + " argument(s)");
        };
        auto requireNumber = [&](size_t index) -> double {
            if (args[index].type != ValueType::Number)
                throw runtime_error(call->name + "() arguments must be numbers");
            return args[index].number;
        };

        if (call->name == "length") {
            requireCount(1);
            if (args[0].type == ValueType::NumberArray)
                return Value::num(static_cast<double>(args[0].numbers.size()));
            if (args[0].type == ValueType::String)
                return Value::num(static_cast<double>(args[0].text.size()));
            throw runtime_error("length() requires a string or number[]");
        }
        if (call->name == "toString") {
            requireCount(1);
            return Value::str(stringify(args[0]));
        }
        if (call->name == "toNumber") {
            requireCount(1);
            if (args[0].type == ValueType::Number)
                return args[0];
            if (args[0].type != ValueType::String)
                throw runtime_error("toNumber() requires a string or number");
            try {
                size_t used = 0;
                double number = stod(args[0].text, &used);
                if (used != args[0].text.size() || !isfinite(number))
                    throw runtime_error("toNumber() received an invalid number");
                return Value::num(number);
            } catch (const invalid_argument&) {
                throw runtime_error("toNumber() received an invalid number");
            } catch (const out_of_range&) {
                throw runtime_error("toNumber() number is out of range");
            }
        }
        if (call->name == "abs" || call->name == "sqrt") {
            requireCount(1);
            double number = requireNumber(0);
            if (call->name == "sqrt" && number < 0)
                throw runtime_error("sqrt() requires a non-negative number");
            return Value::num(call->name == "abs" ? fabs(number) : sqrt(number));
        }
        if (call->name == "min" || call->name == "max") {
            requireCount(2);
            double left = requireNumber(0);
            double right = requireNumber(1);
            return Value::num(call->name == "min" ? min(left, right) : max(left, right));
        }
        if (call->name == "fileExists") {
            requireCount(1);
            if (args[0].type != ValueType::String)
                throw runtime_error("fileExists() requires a string path");
            error_code ec;
            filesystem::path path(args[0].text);
            if (!path.is_absolute())
                path = currentFile.parent_path() / path;
            return Value::boo(filesystem::is_regular_file(path, ec));
        }
        if (call->name == "readFile") {
            requireCount(1);
            if (args[0].type != ValueType::String)
                throw runtime_error("readFile() requires a string path");
            filesystem::path path = resolvePath(args[0].text);
            ifstream input(path, ios::binary);
            if (!input)
                throw runtime_error("Unable to read file: " + path.string());
            ostringstream content;
            content << input.rdbuf();
            if (input.bad())
                throw runtime_error("Failed while reading file: " + path.string());
            return Value::str(content.str());
        }
        if (call->name == "writeFile" || call->name == "appendFile") {
            requireCount(2);
            if (args[0].type != ValueType::String ||
                args[1].type != ValueType::String)
                throw runtime_error(call->name + "() requires string path and content");
            filesystem::path path = currentFile.parent_path() / args[0].text;
            ofstream output(path, ios::binary |
                (call->name == "appendFile" ? ios::app : ios::trunc));
            if (!output)
                throw runtime_error("Unable to write file: " + path.string());
            output.write(args[1].text.data(),
                         static_cast<streamsize>(args[1].text.size()));
            if (!output)
                throw runtime_error("Failed while writing file: " + path.string());
            return Value::boo(true);
        }
        throw runtime_error("Unknown built-in function: " + call->name);
    }

    static string stringify(const Value& v) {
        if (v.type == ValueType::String)
            return v.text;

        if (v.type == ValueType::Boolean)
            return v.boolean ? "true" : "false";
        if (v.type == ValueType::NumberArray) {
            ostringstream a; a << "[";
            for (size_t i=0;i<v.numbers.size();++i) { if(i) a << ", "; a << v.numbers[i]; }
            a << "]"; return a.str();
        }

        ostringstream out;
        out << v.number;
        return out.str();
    }

    static void requireType(
        const Value& v,
        ValueType t,
        const string& name
    ) {
        if (v.type != t) {
            string expected =
                t == ValueType::Number ? "number" :
                t == ValueType::String ? "string" :
                t == ValueType::Boolean ? "boolean" :
                "number[]";

            throw runtime_error(
                "Type mismatch for '" + name +
                "': expected " + expected
            );
        }
    }

    Value eval(Expr* e) {
        if (auto l = dynamic_cast<LiteralExpr*>(e))
            return l->value;

        if (auto v = dynamic_cast<VariableExpr*>(e)) {
            auto p = find(v->name);

            if (!p)
                throw runtime_error("Undefined variable: " + v->name);

            return p->value;
        }

        if (auto a = dynamic_cast<ArrayExpr*>(e)) {
            vector<double> vals;
            for (auto& item : a->elements) { Value v=eval(item.get()); if(v.type!=ValueType::Number) throw runtime_error("number[] elements must be numbers"); vals.push_back(v.number); }
            return Value::arr(move(vals));
        }
        if (auto ix = dynamic_cast<IndexExpr*>(e)) {
            Variable* var=find(ix->name); if(!var) throw runtime_error("Undefined variable: "+ix->name);
            if(var->value.type!=ValueType::NumberArray) throw runtime_error("Indexing requires a number[] array");
            Value iv=eval(ix->index.get());
            size_t index = checkedArrayIndex(iv, var->value.numbers.size());
            return Value::num(var->value.numbers[index]);
        }

        if (auto u = dynamic_cast<UnaryExpr*>(e)) {
            Value r = eval(u->rhs.get());

            if (u->op == TokenType::Not) {
                if (r.type != ValueType::Boolean)
                    throw runtime_error("'not' requires a boolean");
                return Value::boo(!r.boolean);
            }
            if (r.type != ValueType::Number)
                throw runtime_error("Unary '-' requires a number");

            return Value::num(-r.number);
        }

        if (auto call = dynamic_cast<CallExpr*>(e)) {
            static const unordered_set<string> builtins = {
                "length", "toString", "toNumber", "abs", "sqrt", "min",
                "max", "readFile", "writeFile", "appendFile", "fileExists"
            };
            if (builtins.count(call->name))
                return evalBuiltin(call);

            FunctionStmt* fn = findFunction(call->name);
            if (!fn) throw runtime_error("Undefined function: " + call->name);
            if (call->arguments.size() != fn->parameters.size())
                throw runtime_error("Function '" + call->name + "' argument count mismatch");

            vector<Value> args;
            for (auto& arg : call->arguments) args.push_back(eval(arg.get()));

            scopes.emplace_back();
            try {
                for (size_t i = 0; i < args.size(); ++i) {
                    requireType(args[i], fn->parameters[i].second, fn->parameters[i].first);
                    scopes.back().emplace(fn->parameters[i].first,
                                          Variable{fn->parameters[i].second, args[i]});
                }
                runBlock(fn->body);
                throw runtime_error("Function '" + call->name + "' did not return a value");
            } catch (ReturnSignal& signal) {
                Value result = signal.value;
                scopes.pop_back();
                return result;
            } catch (...) {
                scopes.pop_back();
                throw;
            }
        }

        if (auto b = dynamic_cast<BinaryExpr*>(e)) {
            Value l = eval(b->lhs.get());
            if (b->op == TokenType::And || b->op == TokenType::Or) {
                if (l.type != ValueType::Boolean)
                    throw runtime_error("Logical operators require booleans");
                if (b->op == TokenType::And && !l.boolean)
                    return Value::boo(false);
                if (b->op == TokenType::Or && l.boolean)
                    return Value::boo(true);
                Value r = eval(b->rhs.get());
                if (r.type != ValueType::Boolean)
                    throw runtime_error("Logical operators require booleans");
                return Value::boo(r.boolean);
            }
            Value r = eval(b->rhs.get());

            switch (b->op) {
                case TokenType::Plus:
                    if (l.type == ValueType::String &&
                        r.type == ValueType::String)
                        return Value::str(l.text + r.text);

                    if (l.type == ValueType::Number &&
                        r.type == ValueType::Number)
                        return Value::num(l.number + r.number);

                    throw runtime_error(
                        "'+' requires two numbers or two strings"
                    );

                case TokenType::Minus:
                case TokenType::Star:
                case TokenType::Slash:

                    if (l.type != ValueType::Number ||
                        r.type != ValueType::Number)
                        throw runtime_error(
                            "Arithmetic operators require numbers"
                        );

                    if (b->op == TokenType::Minus)
                        return Value::num(l.number - r.number);

                    if (b->op == TokenType::Star)
                        return Value::num(l.number * r.number);

                    if (r.number == 0)
                        throw runtime_error("Division by zero");

                    return Value::num(l.number / r.number);

                case TokenType::Less:
                case TokenType::LessEqual:
                case TokenType::Greater:
                case TokenType::GreaterEqual:

                    if (l.type != ValueType::Number ||
                        r.type != ValueType::Number)
                        throw runtime_error(
                            "Comparison operators require numbers"
                        );

                    if (b->op == TokenType::Less)
                        return Value::boo(l.number < r.number);

                    if (b->op == TokenType::LessEqual)
                        return Value::boo(l.number <= r.number);

                    if (b->op == TokenType::Greater)
                        return Value::boo(l.number > r.number);

                    return Value::boo(l.number >= r.number);

                case TokenType::EqualEqual:
                case TokenType::BangEqual: {
                    bool same = false;

                    if (l.type == r.type) {
                        if (l.type == ValueType::Number)
                            same = l.number == r.number;

                        else if (l.type == ValueType::String)
                            same = l.text == r.text;

                        else if (l.type == ValueType::NumberArray)
                            same = l.numbers == r.numbers;

                        else
                            same = l.boolean == r.boolean;
                    }

                    return Value::boo(
                        b->op == TokenType::EqualEqual
                            ? same
                            : !same
                    );
                }

                default:
                    break;
            }
        }

        throw runtime_error("Internal runtime expression error");
    }

    void runBlock(vector<unique_ptr<Stmt>>& body) {
        for (auto& s : body)
            execute(s.get());
    }

    void runScopedBlock(vector<unique_ptr<Stmt>>& body) {
        scopes.emplace_back();
        try {
            runBlock(body);
            scopes.pop_back();
        } catch (...) {
            scopes.pop_back();
            throw;
        }
    }

    void importModule(const string& requestedPath) {
        filesystem::path modulePath = resolvePath(requestedPath);
        const string key = modulePath.generic_string();
        if (!loadedModules.insert(key).second)
            return;

        ifstream file(modulePath, ios::binary);
        if (!file)
            throw runtime_error("Unable to open module: " + modulePath.string());
        ostringstream source;
        source << file.rdbuf();
        if (file.bad())
            throw runtime_error("Failed while reading module: " + modulePath.string());

        retainedModules.push_back(
            make_unique<vector<unique_ptr<Stmt>>>(
                parseProgram(tokenize(source.str()))));

        filesystem::path previousFile = currentFile;
        currentFile = modulePath;
        try {
            runBlock(*retainedModules.back());
            currentFile = move(previousFile);
        } catch (...) {
            currentFile = move(previousFile);
            throw;
        }
    }

    void execute(Stmt* s) {
        try {
        if (auto fn = dynamic_cast<FunctionStmt*>(s)) {
            if (findFunction(fn->name)) throw runtime_error("Function already declared: " + fn->name);
            functions.emplace(fn->name, fn);
            return;
        }

        if (auto imported = dynamic_cast<ImportStmt*>(s)) {
            importModule(imported->path);
            return;
        }

        if (auto control = dynamic_cast<LoopControlStmt*>(s)) {
            if (control->isBreak) throw BreakSignal{};
            throw ContinueSignal{};
        }

        if (auto ret = dynamic_cast<ReturnStmt*>(s)) {
            throw ReturnSignal{eval(ret->expr.get())};
        }

        // SHOW
        if (auto show = dynamic_cast<ShowStmt*>(s)) {
            cout << stringify(eval(show->expr.get())) << '\n';
            return;
        }

        // DECLARATION
        if (auto d = dynamic_cast<DeclareStmt*>(s)) {
            if (scopes.back().count(d->name))
                throw runtime_error(
                    "Variable already declared: " + d->name
                );

            Value v = eval(d->expr.get());

            requireType(v, d->type, d->name);

            scopes.back().emplace(d->name, Variable{d->type, v});

            return;
        }

        // ASSIGNMENT
        if (auto a = dynamic_cast<AssignStmt*>(s)) {
            auto p = find(a->name);

            if (!p)
                throw runtime_error(
                    "Undefined variable: " + a->name
                );

            Value v = eval(a->expr.get());

            requireType(v, p->declared, a->name);

            p->value = v;
            return;
        }

        if (auto aa=dynamic_cast<ArrayAssignStmt*>(s)) {
            Variable* var=find(aa->name); if(!var) throw runtime_error("Undefined variable: "+aa->name);
            if(var->value.type!=ValueType::NumberArray) throw runtime_error("Array assignment requires number[]");
            Value iv=eval(aa->index.get()); Value vv=eval(aa->value.get());
            if(vv.type!=ValueType::Number) throw runtime_error("Array assigned value must be a number");
            size_t index = checkedArrayIndex(iv, var->value.numbers.size());
            var->value.numbers[index]=vv.number; return;
        }

        // IF / ELSE
        if (auto i = dynamic_cast<IfStmt*>(s)) {
            Value c = eval(i->condition.get());

            if (c.type != ValueType::Boolean)
                throw runtime_error(
                    "if condition must be boolean"
                );

            if (c.boolean)
                runScopedBlock(i->yes);
            else
                runScopedBlock(i->no);

            return;
        }

        // WHILE
        if (auto w = dynamic_cast<WhileStmt*>(s)) {
            int iterations = 0;

            while (true) {
                Value c = eval(w->condition.get());

                if (c.type != ValueType::Boolean)
                    throw runtime_error(
                        "while condition must be boolean"
                    );

                if (!c.boolean)
                    break;

                if (++iterations > 1000000)
                    throw runtime_error(
                        "while loop safety limit exceeded"
                    );

                try {
                    runScopedBlock(w->body);
                } catch (const ContinueSignal&) {
                    continue;
                } catch (const BreakSignal&) {
                    break;
                }
            }
        }
        } catch (const ReturnSignal&) {
            throw;
        } catch (const BreakSignal&) {
            throw;
        } catch (const ContinueSignal&) {
            throw;
        } catch (const exception& error) {
            string message = error.what();
            if (s->line > 0 && message.rfind("Line ", 0) != 0)
                throw runtime_error("Line " + to_string(s->line) + ": " + message);
            throw;
        }
    }

public:
    explicit Runtime(filesystem::path sourcePath)
        : currentFile(filesystem::absolute(move(sourcePath))) {}

    void execute(vector<unique_ptr<Stmt>>& program) {
        error_code ec;
        loadedModules.insert(filesystem::weakly_canonical(currentFile, ec).generic_string());
        runBlock(program);
    }
};

void executeProgram(vector<unique_ptr<Stmt>>& program, filesystem::path sourcePath) {
    Runtime runtime(move(sourcePath));
    runtime.execute(program);
}

} // namespace intent
