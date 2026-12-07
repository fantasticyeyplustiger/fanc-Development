#ifndef fanc_compiler
#define fanc_compiler

#include "chunk.hpp"
#include "scanner.hpp"
#include "table.hpp"
#include "vm.hpp"
#include <cstdint>
#include <string>
#include <unordered_set>
#include <unordered_map>

enum Precedence : uint8_t {
    PREC_NONE,
    PREC_ASSIGNMENT,  // =
    PREC_TERNARY,     // ? :
    PREC_OR,          // or
    PREC_AND,         // and
    PREC_EQUALITY,    // == !=
    PREC_COMPARISON,  // < > <= >=
    PREC_TERM,        // + -
    PREC_FACTOR,      // * /
    PREC_UNARY,       // ! -
    PREC_CALL,        // . ()
    PREC_PRIMARY
};

#define UNDEFINED_SCOPE INT16_MAX - 1

typedef void (*ParseFn)(bool canAssign);

struct ParseRule {
    ParseFn prefix;
    ParseFn infix;
    Precedence precedence;
};

struct Local {
    std::string name;
    int16_t depth;
    uint16_t location;
};

struct Compiler {
    uint16_t count = 0;
    int16_t scopeDepth = 0;

    std::unordered_map<std::string, uint16_t> localMap;
    std::unordered_set<std::string> globals;
    std::unordered_set<uint16_t> localConstants;
    std::unordered_set<std::string> globalConstants;
    Local locals[INT16_MAX];

    Compiler() {
        localMap.reserve(UINT8_MAX);
    }

    void add(Token name);
};

void compile(const char* source);

bool compile(const char* source, Chunk* chunk, Compiler* compiler);

void initRules();
#endif
