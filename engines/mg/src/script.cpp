#include "script.h"

#include <cctype>
#include <cstdlib>

namespace mg {
namespace {

struct Token {
    enum Kind { End, Ident, Int, Str, Punct } kind = End;
    std::string text;
    int ival = 0;
    int line = 0;
};

class Lexer {
public:
    Lexer(const std::string& file, const std::string& src) : file_(file), s_(src) {}

    std::vector<Token> run() {
        std::vector<Token> out;
        int depth = 0;
        bool lineStart = true;
        while (true) {
            skipSpaceAndComments(lineStart);
            if (i_ >= s_.size()) break;
            char c = s_[i_];
            // Preprocessor directives (#include etc.) at top level are ignored, like the original.
            if (c == '#' && lineStart && depth == 0) {
                while (i_ < s_.size() && s_[i_] != '\n') i_++;
                continue;
            }
            lineStart = false;
            Token t;
            t.line = line_;
            if (std::isalpha((unsigned char)c) || c == '_' || c == '&' || c == '$') {
                // '&' / '$' appear at the start of a few file and block names ("&opening").
                size_t b = i_;
                while (i_ < s_.size() && (std::isalnum((unsigned char)s_[i_]) || s_[i_] == '_' ||
                                          (i_ == b && (s_[i_] == '&' || s_[i_] == '$')))) i_++;
                if (i_ == b) { i_++; } // lone '&' or '$': treat as punctuation below
                t.kind = Token::Ident;
                t.text = s_.substr(b, i_ - b);
                if (t.text == "&" || t.text == "$") t.kind = Token::Punct;
            } else if (std::isdigit((unsigned char)c)) {
                size_t b = i_;
                while (i_ < s_.size() && std::isdigit((unsigned char)s_[i_])) i_++;
                t.kind = Token::Int;
                t.text = s_.substr(b, i_ - b);
                t.ival = (int)std::strtol(t.text.c_str(), nullptr, 10);
            } else if (c == '"') {
                i_++;
                std::string v;
                while (i_ < s_.size() && s_[i_] != '"') {
                    if (s_[i_] == '\\' && i_ + 1 < s_.size() && s_[i_ + 1] == '"') {
                        v += '"';
                        i_ += 2;
                        continue;
                    }
                    if (s_[i_] == '\n') line_++;
                    v += s_[i_++];
                }
                if (i_ >= s_.size()) throw ParseError{file_, t.line, "unterminated string"};
                i_++;
                t.kind = Token::Str;
                t.text = v;
            } else {
                static const char* two[] = {"==", "!=", "<=", ">=", "&&", "||"};
                t.kind = Token::Punct;
                t.text = std::string(1, c);
                for (const char* op : two) {
                    if (s_.compare(i_, 2, op) == 0) { t.text = op; break; }
                }
                i_ += t.text.size();
                if (c == '{') depth++;
                if (c == '}') depth--;
            }
            out.push_back(t);
        }
        Token end;
        end.line = line_;
        out.push_back(end);
        return out;
    }

private:
    void skipSpaceAndComments(bool& lineStart) {
        while (i_ < s_.size()) {
            char c = s_[i_];
            if (c == '\n') { line_++; i_++; lineStart = true; continue; }
            if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') { i_++; continue; }
            // UTF-8 BOM / no-break space at line starts.
            if ((unsigned char)c == 0xEF && s_.compare(i_, 3, "\xEF\xBB\xBF") == 0) { i_ += 3; continue; }
            if (c == '/' && i_ + 1 < s_.size() && s_[i_ + 1] == '/') {
                while (i_ < s_.size() && s_[i_] != '\n') i_++;
                continue;
            }
            if (c == '/' && i_ + 1 < s_.size() && s_[i_ + 1] == '*') {
                i_ += 2;
                while (i_ + 1 < s_.size() && !(s_[i_] == '*' && s_[i_ + 1] == '/')) {
                    if (s_[i_] == '\n') line_++;
                    i_++;
                }
                i_ += 2;
                continue;
            }
            break;
        }
    }

    std::string file_;
    const std::string& s_;
    size_t i_ = 0;
    int line_ = 1;
};

bool isTypeName(const std::string& s) {
    return s == "int" || s == "char" || s == "string" || s == "bool" || s.rfind("ST_", 0) == 0;
}

class Parser {
public:
    Parser(const std::string& file, std::vector<Token> toks) : file_(file), t_(std::move(toks)) {}

    ScriptFile run() {
        ScriptFile f;
        f.name = file_;
        out_ = &f.code;
        while (peek().kind != Token::End) {
            // void Name() { ... }
            expectIdent("void");
            Token name = next();
            if (name.kind != Token::Ident) fail(name, "expected block name");
            expect("(");
            expect(")");
            f.blocks[name.text] = (int)f.code.size();
            parseBlock();
            Instr ret;
            ret.kind = Instr::Return;
            ret.line = peek().line;
            f.code.push_back(ret);
        }
        return f;
    }

private:
    const Token& peek(int k = 0) const { return t_[std::min(p_ + k, t_.size() - 1)]; }
    Token next() { Token t = peek(); if (p_ < t_.size() - 1) p_++; return t; }
    bool isPunct(const char* s, int k = 0) const { return peek(k).kind == Token::Punct && peek(k).text == s; }
    bool accept(const char* s) { if (isPunct(s)) { p_++; return true; } return false; }
    void expect(const char* s) { if (!accept(s)) fail(peek(), std::string("expected '") + s + "'"); }
    void expectIdent(const char* s) {
        Token t = next();
        if (t.kind != Token::Ident || t.text != s) fail(t, std::string("expected '") + s + "'");
    }
    [[noreturn]] void fail(const Token& t, const std::string& msg) {
        throw ParseError{file_, t.line, msg + " (near '" + t.text + "')"};
    }

    void emit(Instr in) { out_->push_back(std::move(in)); }
    int pc() const { return (int)out_->size(); }

    void parseBlock() {
        expect("{");
        while (!isPunct("}")) {
            if (peek().kind == Token::End) fail(peek(), "unexpected end of file, missing '}'");
            parseStatement();
        }
        expect("}");
    }

    void parseStatementOrBlock() {
        if (isPunct("{")) parseBlock();
        else parseStatement();
    }

    void parseStatement() {
        const Token& t = peek();
        if (accept(";")) return;
        if (isPunct("{")) { parseBlock(); return; }
        if (t.kind != Token::Ident) fail(t, "expected statement");

        if (t.text == "if") {
            int line = next().line;
            expect("(");
            Instr in;
            in.kind = Instr::If;
            in.expr = parseExpr();
            in.line = line;
            expect(")");
            int ifPc = pc();
            emit(in);
            parseStatementOrBlock();
            if (peek().kind == Token::Ident && peek().text == "else") {
                next();
                int jmpPc = pc();
                Instr j;
                j.kind = Instr::Jump;
                j.line = line;
                emit(j);
                (*out_)[ifPc].jump = pc();
                parseStatementOrBlock();
                (*out_)[jmpPc].jump = pc();
            } else {
                (*out_)[ifPc].jump = pc();
            }
            return;
        }

        if (t.text == "return") { // not used by the games, but harmless
            Instr in;
            in.kind = Instr::Return;
            in.line = next().line;
            accept(";");
            emit(in);
            return;
        }

        // Declaration: int x;  char Item[2];
        if (isTypeName(t.text) && peek(1).kind == Token::Ident) {
            Instr in;
            in.kind = Instr::Decl;
            in.line = t.line;
            in.type = next().text;
            in.name = next().text;
            if (accept("[")) {
                Token n = next();
                if (n.kind != Token::Int) fail(n, "expected array size");
                in.size = n.ival;
                expect("]");
            }
            expect(";");
            emit(in);
            return;
        }

        // Call: Name(args);
        if (isPunct("(", 1)) {
            Instr in;
            in.kind = Instr::Call;
            in.line = t.line;
            in.expr = parsePrimary();
            accept(";"); // a missing ';' before '}' is tolerated
            emit(in);
            return;
        }

        // Assignment: x = expr;  Item[0] = "a";
        Instr in;
        in.kind = Instr::Assign;
        in.line = t.line;
        in.target = parseVariable();
        expect("=");
        in.expr = parseExpr();
        expect(";");
        emit(in);
    }

    Expr parseVariable() {
        Token n = next();
        if (n.kind != Token::Ident) fail(n, "expected variable");
        Expr v;
        v.kind = Expr::Var;
        v.name = n.text;
        v.line = n.line;
        if (accept("[")) {
            v.args.push_back(parseExpr());
            expect("]");
        }
        if (accept(".")) { // member access (ST_* structs): keep as "name.member"
            Token m = next();
            v.name += "." + m.text;
        }
        return v;
    }

    Expr parseExpr() { return parseCompare(); }

    Expr parseCompare() {
        Expr l = parseAdd();
        while (true) {
            MathOp op;
            if (isPunct("==")) op = MathOp::Eq;
            else if (isPunct("!=")) op = MathOp::Ne;
            else if (isPunct("<=")) op = MathOp::Le;
            else if (isPunct(">=")) op = MathOp::Ge;
            else if (isPunct("<")) op = MathOp::Lt;
            else if (isPunct(">")) op = MathOp::Gt;
            else return l;
            int line = next().line;
            l = math(op, std::move(l), parseAdd(), line);
        }
    }

    Expr parseAdd() {
        Expr l = parseMul();
        while (isPunct("+") || isPunct("-")) {
            Token o = next();
            l = math(o.text == "+" ? MathOp::Add : MathOp::Sub, std::move(l), parseMul(), o.line);
        }
        return l;
    }

    Expr parseMul() {
        Expr l = parseUnary();
        while (isPunct("*") || isPunct("/") || isPunct("%")) {
            Token o = next();
            MathOp op = o.text == "*" ? MathOp::Mul : o.text == "/" ? MathOp::Div : MathOp::Mod;
            l = math(op, std::move(l), parseUnary(), o.line);
        }
        return l;
    }

    Expr parseUnary() {
        if (isPunct("-")) {
            Token m = next();
            Expr e = parseUnary();
            if (e.kind == Expr::Int) { e.ival = -e.ival; return e; }
            Expr zero;
            zero.kind = Expr::Int;
            return math(MathOp::Sub, std::move(zero), std::move(e), m.line);
        }
        if (isPunct("+")) { next(); return parseUnary(); }
        return parsePrimary();
    }

    Expr parsePrimary() {
        const Token& t = peek();
        Expr e;
        e.line = t.line;
        if (t.kind == Token::Int) { e.kind = Expr::Int; e.ival = next().ival; return e; }
        if (t.kind == Token::Str) { e.kind = Expr::Str; e.name = next().text; return e; }
        if (accept("(")) { Expr in = parseExpr(); expect(")"); return in; }
        if (t.kind != Token::Ident) fail(t, "expected value");

        const std::string& id = t.text;
        // Constants the original preprocessor replaced textually.
        static const std::map<std::string, int> constants = {
            {"TRUE", 1}, {"FALSE", 0}, {"true", 1}, {"false", 0},
            {"Line_Normal", 0}, {"Line_Continue", 1}, {"Line_WaitForInput", 2},
            {"Line_ContinueAfterTyping", 3}, {"Line_WaitThenContinue", 4},
        };
        auto c = constants.find(id);
        if (c != constants.end()) { next(); e.kind = Expr::Int; e.ival = c->second; return e; }
        if (id == "NULL" || id == "null") { next(); e.kind = Expr::Null; return e; }

        if (isPunct("(", 1)) {
            e.kind = Expr::Call;
            e.name = next().text;
            expect("(");
            while (!isPunct(")")) {
                e.args.push_back(parseExpr());
                if (!accept(",")) break;
                // Trailing comma before ')' is allowed ("ShakeScreen( 1, 2, );").
            }
            expect(")");
            return e;
        }
        return parseVariable();
    }

    static Expr math(MathOp op, Expr l, Expr r, int line) {
        Expr e;
        e.kind = Expr::Math;
        e.op = op;
        e.line = line;
        e.args.push_back(std::move(l));
        e.args.push_back(std::move(r));
        return e;
    }

    std::string file_;
    std::vector<Token> t_;
    size_t p_ = 0;
    std::vector<Instr>* out_ = nullptr;
};

} // namespace

ScriptFile compileScript(const std::string& name, const std::string& source) {
    Lexer lex(name, source);
    Parser parser(name, lex.run());
    return parser.run();
}

} // namespace mg
