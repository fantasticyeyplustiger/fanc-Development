#ifndef fanc_compiler
#define fanc_compiler

#include "chunk.hpp"
#include "scanner.hpp"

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

#define GLOBAL_SCOPE UINT32_MAX - 1

typedef void (*ParseFn)(bool canAssign);

struct ParseRule {
    ParseFn prefix;
    ParseFn infix;
    Precedence precedence;
};

struct Local {
    Token name;
    uint32_t depth;
};

struct LocalArray {
    uint32_t capacity = 0;
    uint32_t count = 0;
    Local* locals = nullptr;

    LocalArray() = default;

    void write(Local local);
    void free(); // Frees from memory.
    void reset() {capacity = 0; count = 0; locals = nullptr;} // Sets all values to default.
};

struct Compiler {
    uint32_t scopeDepth;
    LocalArray localVars;

    void add(Token name);
};

void compile(const char* source);

bool compile(const char* source, Chunk* chunk, Compiler* compiler);

void initRules();
#endif
