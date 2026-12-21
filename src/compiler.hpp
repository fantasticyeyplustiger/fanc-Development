#ifndef fanc_compiler
#define fanc_compiler

#include "chunk.hpp"
#include "scanner.hpp"
#include "object.hpp"
#include <cstdint>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <vector>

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

struct BreakLocation {
    int16_t loopDepth;
    uint32_t location;

    BreakLocation() {}
    BreakLocation(int16_t loopDepth, uint32_t location) : loopDepth(loopDepth), location(location) {}
};

enum FunctionType {
    TYPE_FUNCTION,
    TYPE_SCRIPT
};

struct Compiler {

    ObjFunction* function;
    FunctionType type;

    uint16_t count = 0; // amount of local variables that exist
    int16_t scopeDepth = 0; // amount of "blocks" compiler is currently in
    int16_t inForStatements = 0;

    std::unordered_map<std::string, uint16_t> localMap;
    std::unordered_set<std::string> globals;
    std::unordered_set<uint16_t> localConstants;
    std::unordered_set<std::string> globalConstants;
    std::vector<uint16_t> loopStartAddresses;
    std::vector<BreakLocation> breakLocations;
    Local locals[INT16_MAX];

    bool longAmountOfGlobals = false;
    bool longLongAmountOfGlobals = false;

    Compiler(FunctionType type) : type(type) {
        function = newFunction();
        localMap.reserve(UINT8_MAX);
        globals.reserve(64);
        localConstants.reserve(UINT8_MAX);
        globalConstants.reserve(32);
        loopStartAddresses.reserve(64); // like who's gonna have more than 64 loops lol
        breakLocations.reserve(64);

        Local* local = &locals[count++];
        local -> depth = 0;
        local -> name = "";
        local -> location = 0;
    }

    void add(Token name);
};

ObjFunction* compile(const char* source);

void initRules();
#endif
