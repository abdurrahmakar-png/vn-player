// Test helper: encodes a compiled ScriptFile as an .mg file the way the original compiler does
// (MGSC v1), so tests can check the .mg reader and play a chapter from compiled scripts.
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>

#include "mgfile.h"
#include "script.h"

namespace mgtest {

struct Writer {
    std::string out;
    void i16(int v) { int16_t x = (int16_t)v; out.append((const char*)&x, 2); }
    void i32(int v) { int32_t x = v; out.append((const char*)&x, 4); }
    void u8(int v) { out += (char)v; }
    void str(const std::string& s) {
        uint32_t n = (uint32_t)s.size();
        do { uint8_t c = n & 0x7F; n >>= 7; if (n) c |= 0x80; out += (char)c; } while (n);
        out += s;
    }
};

inline int opcode(const std::string& name) {
    static std::map<std::string, int> idx;
    if (idx.empty()) {
        const auto& ops = mg::mgOpcodes();
        for (size_t i = 0; i < ops.size(); i++) idx.emplace(ops[i].first, (int)i);
    }
    auto it = idx.find(name);
    if (it == idx.end()) throw std::runtime_error("no opcode for " + name);
    return it->second;
}

inline void value(Writer& w, const mg::Expr& e);

inline void call(Writer& w, const mg::Expr& e) {
    int op = opcode(e.name);
    int argc = mg::mgOpcodes()[op].second;
    if ((int)e.args.size() > argc) throw std::runtime_error("too many arguments for " + e.name);
    w.i16(op);
    for (int i = 0; i < argc; i++) {
        if (i < (int)e.args.size()) value(w, e.args[i]);
        else w.i16(1); // Null for missing trailing arguments
    }
}

inline void value(Writer& w, const mg::Expr& e) {
    switch (e.kind) {
    case mg::Expr::Null: w.i16(1); break;
    case mg::Expr::Int: w.i16(2); w.i32(e.ival); break;
    case mg::Expr::Str: w.i16(3); w.str(e.name); break;
    case mg::Expr::Var:
        w.i16(5);
        w.str(e.name);
        if (e.args.empty()) { w.i16(2); w.i32(-1); } else value(w, e.args[0]);
        w.u8(0);
        break;
    case mg::Expr::Call: w.i16(6); call(w, e); break;
    case mg::Expr::Math: w.i16(8); w.i16((int)e.op); value(w, e.args[0]); value(w, e.args[1]); break;
    }
}

inline std::string encode(const mg::ScriptFile& f) {
    // Pass 1 sizes each instruction (jump targets are byte offsets), pass 2 writes them.
    auto emit = [&](Writer& w, const mg::Instr& in, const std::vector<int>& offs, int& line) {
        switch (in.kind) {
        case mg::Instr::Return: w.i16(1); w.i32(line++); w.i16(0); break;
        case mg::Instr::Call: w.i16(1); w.i32(line++); w.i16(2); call(w, in.expr); break;
        case mg::Instr::If:
            w.i16(1); w.i32(line++);
            w.i16(3); value(w, in.expr); w.i32(offs[in.jump]);
            break;
        case mg::Instr::Jump: w.i16(6); w.i32(offs[in.jump]); break;
        case mg::Instr::Decl:
            w.i16(4); w.str(in.type); w.str(in.name);
            if (in.size > 0) { w.i16(2); w.i32(in.size); } else w.i16(1);
            break;
        case mg::Instr::Assign: w.i16(5); value(w, in.target); value(w, in.expr); break;
        }
    };
    std::vector<int> offs(f.code.size() + 1, 0);
    Writer sizing;
    int line = 0;
    for (size_t i = 0; i < f.code.size(); i++) {
        offs[i] = (int)sizing.out.size();
        emit(sizing, f.code[i], std::vector<int>(f.code.size() + 1, 0), line);
    }
    offs[f.code.size()] = (int)sizing.out.size();
    Writer data;
    line = 0;
    for (auto& in : f.code) emit(data, in, offs, line);

    Writer w;
    w.out = "MGSC";
    w.i32(1);
    w.i32((int)f.blocks.size());
    w.i32(0);
    w.i32((int)data.out.size());
    for (auto& [name, pc] : f.blocks) { w.str(name); w.i32(offs[pc]); }
    return w.out + data.out;
}

} // namespace mgtest
