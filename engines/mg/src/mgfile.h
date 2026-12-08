// Compiled MangaGamer scripts (.mg, "MGSC" v1), as shipped in StreamingAssets/CompiledScripts and
// CompiledUpdateScripts of the Steam releases. Decoded into the same ScriptFile the text compiler
// produces, so the interpreter runs either.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "script.h"

namespace mg {

// Throws ParseError on malformed data or unknown opcodes.
ScriptFile loadMg(const std::string& name, const std::string& bytes);

// Opcode table: script command name and argument count, in the engine's opcode order.
const std::vector<std::pair<const char*, int>>& mgOpcodes();

} // namespace mg
