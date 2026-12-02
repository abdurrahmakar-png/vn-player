// MangaGamer "Buriko" script language: parser and compiler.
//
// Scripts are C-like text files (StreamingAssets/Update/*.txt):
//   void Block() { Call(args); if (expr) { ... } else ...; int x; char Item[2]; x = expr; }
// Each file is compiled to a flat instruction list. A block is a start index into that list;
// "statement index" (pc) plus file name is what saves and the call stack store.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace mg {

enum class MathOp { Eq, Ne, Le, Ge, Lt, Gt, Add, Sub, Mul, Div, Mod };

struct Expr {
    enum Kind { Null, Int, Str, Var, Call, Math } kind = Null;
    int ival = 0;           // Int literal
    std::string name;       // Str literal / Var name / Call name
    MathOp op = MathOp::Eq; // Math
    std::vector<Expr> args; // Call arguments; Math: [lhs, rhs]; Var: [index] when indexed
    int line = 0;
};

struct Instr {
    enum Kind { Call, If, Jump, Decl, Assign, Return } kind = Return;
    Expr expr;          // Call: the call; If: condition; Assign: value
    Expr target;        // Assign: the variable (optionally indexed)
    int jump = -1;      // If: target when false; Jump: target
    std::string type;   // Decl: "int" / "char" / ...
    std::string name;   // Decl: variable name
    int size = 0;       // Decl: array size (0 = scalar)
    int line = 0;       // source line, for error messages
};

struct ScriptFile {
    std::string name;                 // lowercase file name without extension
    std::vector<Instr> code;
    std::map<std::string, int> blocks; // block name -> start pc
};

struct ParseError {
    std::string file;
    int line;
    std::string message;
};

// Parses and compiles one script. Throws ParseError on syntax errors.
ScriptFile compileScript(const std::string& name, const std::string& source);

} // namespace mg
