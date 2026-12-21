#include <stdio.h>
#include <stdlib.h>
#include <cstdint>

#include "chunk.hpp"
#include "debug.hpp"
#include "fanc_common.hpp"
#include "compiler.hpp"
#include "scanner.hpp"
#include "value.hpp"
#include "object.hpp"

#ifdef DEBUG_PRINT_CODE
#include "debug.hpp"
#endif

struct Parser {
    Token current;
    Token previous;
    Token previousPrev[3];
    bool hadError = false;
    bool panicMode = false;
    bool stopPrecedence = false;
    bool incremented = false;
};

Parser parser;
Compiler* currentCompiler = nullptr;
Chunk* compilingChunk = nullptr;

ParseRule rules[TOKEN_TYPE_AMOUNT] = {};


static Chunk* currentChunk() {
    return &currentCompiler -> function -> chunk;
}

static void errorAt(Token* token, const char* message){

    if (parser.panicMode) return;

    parser.panicMode = true;
    fprintf(stderr, "[Line %d] Error", token -> line);

    if (token -> type == TOKEN_EOF) {
        fprintf(stderr, " at end");
    }
    else if (token -> type != TOKEN_ERROR) {
        fprintf(stderr, " at '%.*s'", token -> length, token -> start);
    }

    fprintf(stderr, ": %s\n", message);
    parser.hadError = true;
}

static void error(const char* message) {
    errorAt(&parser.previous, message);
}

static void errorAtCurrent(const char* message) {
    errorAt(&parser.current, message);
}

void Compiler::add(Token name){

    if (count >= UINT16_MAX){
        error("Too many local variables in function!");
        return;
    }

    std::string varName = std::string(name.start);

    varName.resize(name.strLength);

    Local* local = &currentCompiler -> locals[currentCompiler -> count++];

    local -> name = varName;
    local -> depth = -1;
    local -> location = count;
}

static void rollback() {
    parser.current = parser.previous;
    parser.previous = parser.previousPrev[0];
    parser.previousPrev[0] = parser.previousPrev[1];
    parser.previousPrev[1] = parser.previousPrev[2];
    scanner.current = scanner.start;
    scanner.start = scanner.previous;
}

static void advance() {
    parser.previousPrev[2] = parser.previousPrev[1];
    parser.previousPrev[1] = parser.previousPrev[0];
    parser.previousPrev[0] = parser.previous;
    parser.previous = parser.current;

    // scans next token
    // if token is NOT an error it breaks
    // otherwise it scans again for a valid token
    for (;;){
        parser.current = scanToken();

        if (parser.current.type != TOKEN_ERROR) break;

        errorAtCurrent(parser.current.start);
    }
}

static void consume(TokenType type, const char* message){
    if (parser.current.type == type) {
        advance();
        return;
    }

    errorAtCurrent(message);
}

static bool check(TokenType type) { return parser.current.type == type; }

static bool nextIs(TokenType type) {

    if (parser.current.type != type) return false;

    advance();
    return true;
}

static bool nextIsAny(const TokenType* types, const uint8_t length) {
    for (uint8_t i = 0; i < length; ++i) {
        if (check(types[i])) {advance(); return true;}
    }
    return false;
}

// john forward declaration over here
static void declaration();
static void funcDeclaration();
static void varDeclaration();
static void constDeclaration();
static void letDeclaration();
static void statement();
static void printStatement();
static void ifStatement();
static void emitBreakStatements();
static void whileStatement();
static void forStatement();
static void breakStatement();
static void continueStatement();
static void endScope();
static void block();
static void expressionStatement();

static void expression();
static ParseRule* getRule(TokenType type);
static void parsePrecedence(Precedence precedence);
static uint32_t parseVariable(const char* errorMsg);
static ObjFunction* endCompiler();

ObjFunction* compile(const char* source){

    Compiler compiler{TYPE_SCRIPT};

    currentCompiler = &compiler;

    initRules();
    initScanner(source);
    advance();

    while (!nextIs(TOKEN_EOF)) declaration();

    ObjFunction* function = endCompiler();
    disassembleChunk(&function -> chunk, "<script>");
    return parser.hadError ? nullptr : function;
}

static void emitByte(uint8_t byte) {
    currentChunk() -> write(byte, parser.previous.line);
}

static void emitBytes(uint32_t bytes) {

    if (bytes < UINT8_MAX) emitByte(uint8_t(bytes & 0xFF));

    else if (bytes < UINT16_MAX) {
        emitByte(uint8_t((bytes >>  8) & 0xFF));
        emitByte(uint8_t(bytes & 0xFF));
    }

    else {
        emitByte(uint8_t((bytes >> 24) & 0xFF));
        emitByte(uint8_t((bytes >> 16) & 0xFF));
        emitByte(uint8_t((bytes >>  8) & 0xFF));
        emitByte(uint8_t(bytes & 0xFF));
    }
}

static void emitBytes(uint8_t byte1, uint8_t byte2) {
    emitByte(byte1);
    emitByte(byte2);
}

static void emitBytes(uint8_t byte1, uint8_t byte2, uint8_t byte3) {
    emitByte(byte1);
    emitByte(byte2);
    emitByte(byte3);
}

static void emitBytes(uint8_t byte1, uint8_t byte2, uint8_t byte3, uint8_t byte4) {
    emitByte(byte1);
    emitByte(byte2);
    emitByte(byte3);
    emitByte(byte4);
}

static uint32_t emitJump(uint8_t instruction) {
    emitByte(instruction);
    emitBytes(0xFF, 0xFF); // Placeholders
    return currentChunk() -> count - 2;
}

static void emitReturn() {
    emitByte(OP_RETURN);
}

static void emitConstant(Value value) {
    currentChunk() -> writeConstant(value, parser.previous.line);
}

static ObjFunction* endCompiler() {
    emitReturn();
    ObjFunction* function = currentCompiler -> function;
    #ifdef DEBUG_PRINT_CODE
    if (!parser.hadError) {
        disassembleChunk(currentChunk(), function -> name != nullptr ?
            function -> name -> chars : "<script>");
    }
    #endif

    return function;
}

static void markInitialized() {
    if (currentCompiler -> scopeDepth == 0) return; // So functions don't do the below code

    if (currentCompiler -> count == 0)
        currentCompiler -> locals[currentCompiler -> count].depth = currentCompiler -> scopeDepth;
    else
        currentCompiler -> locals[currentCompiler -> count - 1].depth = currentCompiler -> scopeDepth;
}

static void defineVariable(uint32_t global){

    // Local variable, not global
    if (currentCompiler -> scopeDepth > 0) {
        markInitialized();
        return;
    }

    if (global < UINT8_MAX) emitBytes(OP_DEFINE_GLOBAL, uint8_t(global));

    else if (global < UINT16_MAX) {
        currentCompiler -> longAmountOfGlobals = true;
        emitByte(OP_DEFINE_GLOBAL_LONG);
    }

    else [[unlikely]] {
        currentCompiler -> longLongAmountOfGlobals = true;
        emitByte(OP_DEFINE_GLOBAL_LONG_LONG);
    }

    emitBytes(global);
}

static void binary(bool canAssign){
    TokenType operatorType = parser.previous.type;
    ParseRule* rule = getRule(operatorType);
    parsePrecedence((Precedence)(rule -> precedence + 1));

    switch (operatorType) {
        case TOKEN_PLUS:   emitByte(OP_ADD); break;
        case TOKEN_MINUS:  emitByte(OP_SUBTRACT); break;
        case TOKEN_STAR:   emitByte(OP_MULTIPLY); break;
        case TOKEN_SLASH:  emitByte(OP_DIVIDE); break;

        case TOKEN_NOT_EQUAL:     emitByte(OP_NOT_EQUAL); break;
        case TOKEN_EQUAL_EQUAL:   emitByte(OP_EQUAL); break;
        case TOKEN_GREATER:       emitByte(OP_GREATER); break;
        case TOKEN_GREATER_EQUAL: emitByte(OP_GREATER_EQUAL); break;
        case TOKEN_LESS:          emitByte(OP_LESS); break;
        case TOKEN_LESS_EQUAL:    emitByte(OP_LESS_EQUAL); break;

        default: return; // Unreachable.
    }
}

static void literal(bool canAssign) {
    switch (parser.previous.type) {
        case TOKEN_FALSE: emitByte(OP_FALSE); break;
        case TOKEN_NIL:   emitByte(OP_NIL); break;
        case TOKEN_TRUE:  emitByte(OP_TRUE); break;
        default: return; // Unreachable.
    }
}

static void numberFloat(bool canAssign) {
    double value = strtod(parser.previous.start, nullptr);
    emitConstant(FLOAT_VAL(value));
}

static void numberInt(bool canAssign) {
    auto value = strtol(parser.previous.start, nullptr, 10);
    emitConstant(INT_VAL((int32_t) value));
}

static void string(bool canAssign) {
    emitConstant(
        OBJ_VAL(copyString(parser.previous.start + 1, parser.previous.length - 2, parser.previous.strLength))
    );
}

// Returns a value's address. Value is always an ObjString.
// Writes a constant to currentChunk().
static uint32_t identifierConstant(Token* name){
    return currentChunk() ->
        writeConstant(
            OBJ_VAL(copyString(
                name -> start,
                name -> length,
                name -> strLength)),
            parser.previous.line);
}

static bool identifiersEqual(const Token &a, const std::string b) {
    if (a.length != b.length()) return false;

    auto aStr = std::string(a.start);

    aStr.resize(a.strLength);

    return aStr == b;
}

inline static bool existsInGlobals(std::string name) {
    return currentCompiler -> globals.find(name) != currentCompiler -> globals.end();
}

static int32_t resolveLocal(Token &name, bool &isLocal) {

    auto aStr = std::string(name.start);

    aStr.resize(name.strLength);

    auto it = currentCompiler -> localMap.find(aStr);

    // If it's in localMap, it's already resolved.
    if (it != currentCompiler -> localMap.end()) {
        isLocal = true;
        return it -> second;
    }

    if (currentCompiler -> count == 0) return 0; // No local variables

    for (int32_t i = currentCompiler -> count - 1; i >= 0; --i) {
        Local* local = &currentCompiler -> locals[i];
            
        if (identifiersEqual(name, local -> name)) {

            if (local -> depth == -1) {

                if (existsInGlobals(local -> name)) {
                    local -> location = i;
                    currentCompiler -> localMap.insert({local -> name, i});
                    return 0; // If depth is -1, variable hasn't been initialized yet.
                }
                else
                    error("Can't read local variable in its own initializer!");
            }

            local -> location = i;
            currentCompiler -> localMap.insert({local -> name, i});
            isLocal = true;
            return i;
        }
    }

    return 0;
}

static void namedVariable(Token name, bool canAssign) {

    bool isLocal = false;
    uint8_t getOp, setOp;
    uint32_t arg = resolveLocal(name, isLocal);

    if (isLocal){

        if (arg < UINT8_MAX){
            getOp = OP_GET_LOCAL;
            setOp = OP_SET_LOCAL;
        }
        else {
            getOp = OP_GET_LOCAL_LONG;
            setOp = OP_SET_LOCAL_LONG;
        }
    }

    else {
        arg = identifierConstant(&name);

        if (arg < UINT8_MAX) {
            getOp = OP_GET_GLOBAL;
            setOp = OP_SET_GLOBAL;
        }
        else if (arg < UINT16_MAX) {
            getOp = OP_GET_GLOBAL_LONG;
            setOp = OP_SET_GLOBAL_LONG;
        }
        else {
            getOp = OP_GET_GLOBAL_LONG_LONG;
            setOp = OP_SET_GLOBAL_LONG_LONG;
        }
    }

    if (canAssign && nextIs(TOKEN_EQUAL)) {

        if (isLocal && currentCompiler -> localConstants.find(arg) != currentCompiler -> localConstants.end())
            error("Cannot assign another value to a constant!");
        
        else {
            std::string strName = name.start;
            strName.resize(name.length);

            if (currentCompiler -> globalConstants.find(strName) != currentCompiler -> globalConstants.end())
                error("Cannot assign another value to a constant!");
        }
        

        expression();
        emitByte(setOp);
        emitBytes(arg);
    }
    else {
        emitByte(getOp);
        emitBytes(arg);
    }
    
}

static void variable(bool canAssign) {
    namedVariable(parser.previous, canAssign);
}

static void grouping(bool canAssign) {
    expression();
    consume(TOKEN_RIGHT_PAREN, "Expected ')' after expression!");
}

static void unary(bool canAssign) {
    TokenType operatorType = parser.previous.type;

    // Gets operand
    parsePrecedence(PREC_UNARY);

    switch (operatorType) {
        case TOKEN_NOT:       emitByte(OP_NOT); break;
        case TOKEN_MINUS:     emitByte(OP_NEGATE); break;
        //case TOKEN_PLUS: ignore
        default: return; // Unreachable.
    }
}

static void patchJump(uint16_t offset) {
    Chunk* chunk = currentChunk();
    uint32_t jump = chunk -> count - offset - 2;

    if (jump > UINT16_MAX) error("Too much code in if statement!");

    chunk -> code[offset] = (jump >> 8) & 0xff;
    chunk -> code[offset + 1] = jump & 0xff;
}

static void and_(bool canAssign) {
    uint32_t endJump = emitJump(OP_JUMP_IF_FALSE);

    emitByte(OP_POP); // pop result of comparison
    parsePrecedence(PREC_AND);

    patchJump(endJump);
}

static void or_(bool canAssign) {
    uint32_t endJump = emitJump(OP_JUMP_IF_TRUE);

    emitByte(OP_POP); // pop result of comparison
    parsePrecedence(PREC_OR);

    patchJump(endJump);
}

static void expression() {
    parsePrecedence(PREC_ASSIGNMENT);
}

static void synchronize() {
    parser.panicMode = false;
    return;

    while (parser.current.type != TOKEN_EOF) {
        if (parser.previous.type == TOKEN_SEMICOLON) return;

        switch (parser.previous.type) {
            case TOKEN_CLASS:
            case TOKEN_FUNC:
            case TOKEN_VAR:
            case TOKEN_FOR:
            case TOKEN_IF:
            case TOKEN_WHILE:
            case TOKEN_PRINT:
            case TOKEN_RETURN:
                return;
            default:; // Does nothing
        }

        advance();
    }
}

static bool nextIsVarDeclaration(){
    const TokenType declTypes[5] = {TOKEN_VAR, TOKEN_BOOL, TOKEN_INT, TOKEN_FLOAT, TOKEN_STR};
    const TokenType* declTypesPtr = declTypes;

    return nextIsAny(declTypesPtr, 5);
}

static void declaration() {

    if (nextIs(TOKEN_FUNC)) funcDeclaration();
    if (nextIsVarDeclaration()) varDeclaration();
    //else if (nextIs(TOKEN_LET)) letDeclaration();
    else if (nextIs(TOKEN_CONST)) constDeclaration();
    else statement();

    if (parser.panicMode) synchronize();
}

static void funcDeclaration() {
    uint32_t global = parseVariable("Expected function name!");
    markInitialized();
    function(TYPE_FUNCTION);
    defineVariable(global);
}

static void constDeclaration() {
    uint32_t global = parseVariable("Expected constant name!");
    std::string name = parser.previous.start;
    name.resize(parser.previous.length);

    if (nextIs(TOKEN_EQUAL)) expression();
    else error("Constant must be initialized!");

    nextIs(TOKEN_SEMICOLON);

    if (currentCompiler -> scopeDepth > 0)
        currentCompiler -> localConstants.insert(uint16_t(global));
    else
        currentCompiler -> globalConstants.insert(name);

    defineVariable(global);
}

static void letDeclaration(){
    uint32_t global = parseVariable("Expected variable name!");

    if (nextIs(TOKEN_EQUAL)) expression();
    else error("Let must be initialized!");

    nextIs(TOKEN_SEMICOLON);

    defineVariable(global);
}

static void varDeclaration(){
    uint32_t global = parseVariable("Expected variable name!");

    if (nextIs(TOKEN_EQUAL)) {
        expression();
    }
    else emitByte(OP_NIL);

    nextIs(TOKEN_SEMICOLON);

    defineVariable(global);
}

static void statement() {

    switch (parser.current.type) {
        case TOKEN_PRINT:    advance(); printStatement(); break;
        case TOKEN_IF:       advance(); ifStatement(); break;
        case TOKEN_WHILE:    advance(); whileStatement(); break;
        case TOKEN_FOR:      advance(); forStatement(); break;
        case TOKEN_BREAK:    advance(); breakStatement(); break;
        case TOKEN_CONTINUE: advance(); continueStatement(); break;
        case TOKEN_LEFT_BRACE: {
            advance(); 
            currentCompiler -> scopeDepth++;
            block();
            endScope();
            break;
        }
        default: expressionStatement();
    }
}

// Creates a block for a while statement.
// Used so that loop can emit break statements.
// Regular 'statement()' method can't detect those.
static void whileBlock() {
    advance();
    currentCompiler -> scopeDepth++;
    block();
    endScope();
    emitBreakStatements();
}

static void expressionStatement() {
    expression();
    nextIs(TOKEN_SEMICOLON);
    emitByte(OP_POP);
}

static void endScope() {
    currentCompiler -> scopeDepth--;

    uint32_t popAmount = 0;

    while (currentCompiler -> count > 0 &&
           currentCompiler -> locals[currentCompiler -> count - 1].depth >
           currentCompiler -> scopeDepth) {

            popAmount++;
            currentCompiler -> count--;

            // free dangling pointers in localMap
            std::string key = currentCompiler -> locals[currentCompiler -> count].name;
            auto remove = currentCompiler -> localMap.find(key);

            currentCompiler -> localMap.erase(remove);
        }

    if (popAmount == 0) return;
    
    if (popAmount == 1) emitByte(OP_POP);
    
    else if (popAmount < UINT8_MAX) {
        emitBytes(
            OP_POPN,
            uint8_t(popAmount & 0xFF)
        );
    }

    else {

        (popAmount < UINT16_MAX) ? emitByte(OP_POPN_LONG) : emitByte(OP_POPN_LONG_LONG);

        emitBytes(popAmount);

    }
}

static void block() {
    while (!check(TOKEN_RIGHT_BRACE) && !check(TOKEN_EOF)) {
        declaration();
    }
    consume(TOKEN_RIGHT_BRACE, "Expected '}' after block!");
}

static void function(FunctionType type) {
    Compiler compiler{type};
    
    currentCompiler = &compiler;
    currentCompiler -> scopeDepth++;

    consume(TOKEN_LEFT_PAREN, "Expected '(' before function name!");
    consume(TOKEN_RIGHT_PAREN, "Expected ')' after function parameters!");
    consume(TOKEN_LEFT_BRACE, "Expected '{' before function body!");
    block();

    ObjFunction* function = endCompiler();
    emitBytes(OP_CONSTANT);
}

static void printStatement() {
    expression();
    nextIs(TOKEN_SEMICOLON); // Consumes if exists, but isn't necessary
    emitByte(OP_PRINT);
}

static void ifStatement() {
    expression();

    uint32_t thenJump = emitJump(OP_JUMP_IF_FALSE);
    emitByte(OP_POP);
    statement();

    uint32_t elseJump = emitJump(OP_JUMP);

    // +1 to keep the op_pop in mind
    patchJump(thenJump);
    emitByte(OP_POP);

    if (nextIs(TOKEN_ELIF)) ifStatement();
    else if (nextIs(TOKEN_ELSE)) statement();

    patchJump(elseJump);
}

static void ternary(bool canAssign) {
    uint32_t thenJump = emitJump(OP_JUMP_IF_FALSE);
    emitByte(OP_POP);
    expression();

    uint32_t elseJump = emitJump(OP_JUMP);

    // +1 to keep the op_pop in mind
    patchJump(thenJump);
    emitByte(OP_POP);

    nextIs(TOKEN_COLON);
    expression();

    patchJump(elseJump);
}

static void emitLoop(uint32_t loopStart) {
    emitByte(OP_LOOP);

    uint32_t offset = currentChunk() -> count - loopStart + 2;
    if (offset > UINT16_MAX) error("Loop body too large!");

    emitByte((offset >> 8) & 0xff);
    emitByte(offset & 0xff);
}

static void emitBreakStatements() {
    int breakCount = 0;
    for (auto breakLocation : currentCompiler -> breakLocations) {
        if (breakLocation.loopDepth == currentCompiler -> scopeDepth + 1) {
            patchJump(breakLocation.location);
            ++breakCount;
        }
    }
    
    if (breakCount != 0)
        currentCompiler -> breakLocations.resize(currentCompiler -> breakLocations.size() - breakCount);
}

static void whileStatement() {
    uint32_t loopStart = currentChunk() -> count;
    currentCompiler -> loopStartAddresses.push_back(loopStart);

    // condition
    expression();

    uint32_t exitJump = emitJump(OP_JUMP_IF_FALSE);

    emitByte(OP_POP);
    
    statement();

    emitLoop(loopStart);

    patchJump(exitJump);
    emitByte(OP_POP);

    emitBreakStatements();

    currentCompiler -> loopStartAddresses.pop_back();
}

static void forStatement(){

    currentCompiler -> scopeDepth++;
    currentCompiler -> inForStatements++;

    // optional
    bool hasOpeningParen = nextIs(TOKEN_LEFT_PAREN);

    // Creates initializer
    if (nextIsVarDeclaration()) varDeclaration();
    else if (nextIs(TOKEN_CONST)) {
        error("Constant cannot be declared as for statement initializer!");
        constDeclaration(); // Parse it anyway
    }

    // semicolon is optional
    nextIs(TOKEN_SEMICOLON);

    // technically optional but i think it lowk looks ugly without it so we do this
    if (!hasOpeningParen && nextIs(TOKEN_RIGHT_PAREN))
        error("Closing ')' requires an opening '(' before it in 'for' statement!");

    uint32_t loopStart = currentChunk() -> count;
    int32_t exitJump = -1;
    currentCompiler -> loopStartAddresses.push_back(loopStart);

    if (!nextIs(TOKEN_SEMICOLON)) {
        expression();
        nextIs(TOKEN_SEMICOLON);
        exitJump = emitJump(OP_JUMP_IF_FALSE);
        emitByte(OP_POP);
    }

    // technically optional but i think it lowk looks ugly without it so we do this
    if (!hasOpeningParen && nextIs(TOKEN_RIGHT_PAREN))
        error("Closing ')' requires an opening '(' before it in 'for' statement!");

    else if (!nextIs(TOKEN_RIGHT_BRACE) && !nextIs(TOKEN_RIGHT_PAREN)) {
        uint32_t bodyJump = emitJump(OP_JUMP); // jumps over increment expression
        uint32_t incrementStart = currentChunk() -> count;
        expression();
        emitByte(OP_POP);
        
        emitLoop(loopStart); // loops back to condition
        loopStart = incrementStart;
        patchJump(bodyJump);
    }

    // need to check once again, but make sure to consume it (no short circuit)
    if (nextIs(TOKEN_RIGHT_PAREN) && !hasOpeningParen)
        error("Closing ')' requires an opening '(' before it in 'for' statement!");

    statement();

    emitLoop(loopStart);

    // jumps over increment expression
    if (exitJump != -1) {
        patchJump(exitJump);
        emitByte(OP_POP);
    }

    emitBreakStatements();
    endScope();

    currentCompiler -> inForStatements--;
    currentCompiler -> loopStartAddresses.pop_back();
}

static void breakStatement() {

    if (currentCompiler -> loopStartAddresses.empty()) error("'break' used outside loop!");

    BreakLocation location{currentCompiler -> scopeDepth, emitJump(OP_JUMP)};

    currentCompiler -> breakLocations.push_back(location);

    nextIs(TOKEN_SEMICOLON);
}

static void continueStatement() {

    if (currentCompiler -> loopStartAddresses.empty()) {
        error("'continue' used outside loop!");
        return;
    }

    uint16_t offset = currentCompiler -> loopStartAddresses.back();
    uint8_t highByte = offset >> 8 & 0xFF;
    uint8_t lowByte = offset & 0xFF;

    emitByte(OP_JUMP);
    emitBytes(highByte, lowByte);

    nextIs(TOKEN_SEMICOLON);
}

static ParseRule* getRule(TokenType type) {
    return &rules[type];
}

static void prefixIorD(bool canAssign);

bool parsePrefixIncrement(bool canAssign) {
    if (parser.current.type != TOKEN_IDENTIFIER) return true;

    advance(); // prefix increment calculates variable

    if (canAssign && nextIs(TOKEN_EQUAL))
        error("Invalid assignment target!");

    parser.incremented = true;
    synchronize();

    // Means expression ended and shouldn't parse precedence if true
    return getRule(parser.current.type) -> infix == nullptr;
}

void parsePrecedence(Precedence precedence) {
    advance();

    ParseFn prefixRule = getRule(parser.previous.type) -> prefix;

    bool canAssign = precedence <= PREC_ASSIGNMENT;

    if (prefixRule == nullptr){
        
        switch (parser.previous.type) {
            case TOKEN_RIGHT_PAREN:
                if (currentCompiler -> inForStatements > 0) return;
                else error("Closing ')' requires an opening '(' before it!");
                break;

            // Only possible in this case
            case TOKEN_ELIF:
            case TOKEN_ELSE: error("Add curly braces when prior 'if' contains more than one statement!"); break;
            default: error("Expected expression!");
        }

        return;
    }

    prefixRule(canAssign);

    // increment operator has two different precedences, so this fixes it
    if (prefixRule == prefixIorD && parsePrefixIncrement(canAssign)) return;

    while (precedence <= getRule(parser.current.type) -> precedence){
        advance();
        ParseFn infixRule = getRule(parser.previous.type) -> infix;
        infixRule(canAssign);

        if (parser.stopPrecedence) {
            parser.stopPrecedence = false;
            rollback();
            break;
        }
    }

    if (canAssign && nextIs(TOKEN_EQUAL))
        error("Invalid assignment target!");
}

static void declareVariable() {
    if (currentCompiler -> scopeDepth == 0) {

        std::string name = parser.previous.start;
        name.resize(parser.previous.length);

        currentCompiler -> globals.insert(name);

        return;
    }

    // If it does equal zero, no local variables yet
    // Process can be skipped
    if (currentCompiler -> count != 0){
        for (int32_t i = currentCompiler -> count - 1; i >= 0; i--) {
            Local* local = &currentCompiler -> locals[i];

            if (local -> depth != -1 && local -> depth > currentCompiler -> scopeDepth) break;

            if (identifiersEqual(parser.previous, local -> name))
                error("Already a variable with this name in this scope.");
        }
    }

    currentCompiler -> add(parser.previous);
}

uint32_t parseVariable(const char* errorMsg) {
    consume(TOKEN_IDENTIFIER, errorMsg);

    declareVariable();
    if (currentCompiler -> scopeDepth > 0) return 0;

    return identifierConstant(&parser.previous);
}

static void prefixIorD(bool canAssign) {
    TokenType operatorType = parser.previous.type;

    if (parser.current.type != TOKEN_IDENTIFIER) {
        errorAt(&parser.current, "Can only increment variables!");
        return;
    }

    std::string variable = parser.current.start;
    variable.resize(parser.current.length);

    emitByte(OP_INCREMENT);

    uint8_t flags = (operatorType == TOKEN_INCREMENT) ? 0 : INC_DECREMENT;
    
    if (currentCompiler -> localMap.find(variable) != currentCompiler -> localMap.end()) {
        uint16_t location = currentCompiler -> localMap.find(variable) -> second;

        if (currentCompiler -> localConstants.find(location) != currentCompiler -> localConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            fprintf(stderr, "[Line %d] Error: ", parser.current.line);
            fprintf(stderr, msg.c_str());
        }

        if (location >= UINT8_MAX)
            flags |= INC_LONG;

        emitByte(flags);
        emitBytes(location);
    }
    else {

        if (currentCompiler -> globalConstants.find(variable) != currentCompiler -> globalConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            errorAt(&parser.current, msg.c_str());
        }
        else if (currentCompiler -> globals.find(variable) == currentCompiler -> globals.end()) 
            errorAt(&parser.current, "Cannot increment undefined variable!");

        flags |= INC_GLOBAL;

        if (currentCompiler -> longLongAmountOfGlobals)
            flags |= (INC_LONG_LONG | INC_LONG);

        else if (currentCompiler -> longAmountOfGlobals)
            flags |= INC_LONG;

        emitByte(flags);
        identifierConstant(&parser.current);
        
        // For some reason it adds an extra unneeded byte so we just make sure we override it
        currentChunk() -> count--;
    }
}

static void postfixIorD(bool canAssign) {
    uint8_t flags = (parser.previous.type == TOKEN_INCREMENT) ? 0 : INC_DECREMENT;

    flags |= INC_POST_FIX;

    Chunk* chunk = currentChunk();
    
    // 0 (aka chunk -> count) would be from the current, undefined bytecode instruction
    // -1 would be location operand
    // -2 would be OP_GET_GLOBAL or OP_GET_LOCAL bytecode instruction
    uint32_t index = chunk -> count - 2;
    uint8_t lastOpCode = chunk -> code[index];

    if (parser.incremented) {
        parser.incremented = false;
        parser.stopPrecedence = true;    
    }

    std::string variable = parser.previousPrev[0].start;
    variable.resize(parser.previousPrev[0].length);

    if (lastOpCode == OP_GET_GLOBAL) {

        flags |= INC_GLOBAL;

        if (currentCompiler -> globalConstants.find(variable) != currentCompiler -> globalConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            errorAt(&parser.previousPrev[0], msg.c_str());
        }

        // Otherwise, location of variable is lost
        emitByte(chunk -> code[index + 1]);

        chunk -> code[index] = OP_INCREMENT;
        chunk -> code[++index] = flags;

        disassembleChunk(currentChunk(), "Post-Emit");

        return;
    }
    else if (lastOpCode == OP_GET_LOCAL) {

        // if OP_GET_LOCAL already emitted variable definitely exists in map
        uint16_t location = currentCompiler -> localMap.find(variable) -> second;

        if (currentCompiler -> localConstants.find(location) != currentCompiler -> localConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            errorAt(&parser.previousPrev[0], msg.c_str());
        }
        
        emitByte(chunk -> code[index + 1]);

        chunk -> code[index] = OP_INCREMENT;
        chunk -> code[++index] = flags;
        return;
    }

    // go backwards in chunk's code even further to check for a long operand
    lastOpCode = chunk -> code[--index];
    variable = parser.previousPrev[1].start;
    variable.resize(parser.previousPrev[1].length);

    if (lastOpCode == OP_GET_GLOBAL_LONG) {

        flags |= INC_GLOBAL | INC_LONG;

        if (currentCompiler -> globalConstants.find(variable) != currentCompiler -> globalConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            errorAt(&parser.previousPrev[1], msg.c_str());
        }

        uint8_t lowByte = chunk -> code[index + 1];
        emitByte(chunk -> code[index + 2]);

        // Goes from
        // OP_GET_GLOBAL_LONG | OPERAND_BYTE | OPERAND_BYTE
        // to
        // OP_INCREMENT       | FLAGS        | OPERAND_BYTE | OPERAND_BYTE

        chunk -> code[index] = OP_INCREMENT;
        chunk -> code[++index] = flags;
        chunk -> code[++index] = lowByte;
        return;
    }
    else if (lastOpCode == OP_GET_LOCAL_LONG) {
        flags |= INC_LONG;

        // if OP_GET_LOCAL already emitted variable definitely exists in map
        uint16_t location = currentCompiler -> localMap.find(variable) -> second;

        if (currentCompiler -> localConstants.find(location) != currentCompiler -> localConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            errorAt(&parser.previousPrev[1], msg.c_str());
        }
        
        uint8_t lowByte = chunk -> code[index + 1];
        emitByte(chunk -> code[index + 2]);

        // Goes from
        // OP_GET_LOCAL_LONG | OPERAND_BYTE | OPERAND_BYTE
        // to
        // OP_INCREMENT      | FLAGS        | OPERAND_BYTE | OPERAND_BYTE

        chunk -> code[index] = OP_INCREMENT;
        chunk -> code[++index] = flags;
        chunk -> code[++index] = lowByte;
        return;
    }

    // go backwards in chunk's code even further to check for a long long operand
    index -= 2; // long long is 2 bytecodes less, not 1
    lastOpCode = chunk -> code[index];
    variable = parser.previousPrev[2].start;
    variable.resize(parser.previousPrev[2].length);

    if (lastOpCode == OP_GET_GLOBAL_LONG_LONG) {
        flags |= INC_GLOBAL | INC_LONG | INC_LONG_LONG;

        if (currentCompiler -> globalConstants.find(variable) != currentCompiler -> globalConstants.end()) {
            std::string msg = "Can't change the value of constant '";
            msg += variable + "' with ";
            msg += (parser.previous.type == TOKEN_INCREMENT) ? "++!" : "--!";

            errorAt(&parser.previousPrev[2], msg.c_str());
        }

        uint8_t highByte = chunk -> code[index + 3];
        uint8_t midByte  = chunk -> code[index + 2];
        uint8_t lowByte  = chunk -> code[index + 3];
        emitByte(chunk -> code[index + 4]);

        // Goes from
        // OP_GET_GLOBAL_LONG_LONG | OPERAND_BYTE | OPERAND_BYTE | OPERAND_BYTE | OPERAND_BYTE
        // to
        // OP_INCREMENT            | FLAGS        | OPERAND_BYTE | OPERAND_BYTE | OPERAND_BYTE | OPERAND_BYTE

        chunk -> code[index] = OP_INCREMENT;
        chunk -> code[++index] = flags;
        chunk -> code[++index] = highByte;
        chunk -> code[++index] = midByte;
        chunk -> code[++index] = lowByte;
    }
    else {
        if (parser.current.type != TOKEN_IDENTIFIER)
            error("Can only increment variables!");
        else parser.stopPrecedence = true;
    }

}

static void continueError(bool canAssign) {
    error("Keyword 'continue' cannot be used in an expression!");
}

static void breakError(bool canAssign) {
    error("Keyword 'break' cannot be used in an expression!");
}

void initRules(){
    rules[TOKEN_LEFT_PAREN]    = {grouping,    nullptr,   PREC_NONE};
    rules[TOKEN_RIGHT_PAREN]   = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_LEFT_BRACE]    = {nullptr,     nullptr,   PREC_NONE}; 
    rules[TOKEN_RIGHT_BRACE]   = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_COMMA]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_DOT]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_INCREMENT]     = {prefixIorD, postfixIorD, PREC_ASSIGNMENT};
    rules[TOKEN_DECREMENT]     = {prefixIorD, postfixIorD, PREC_ASSIGNMENT};
    rules[TOKEN_MINUS]         = {  unary,      binary,   PREC_TERM};
    rules[TOKEN_PLUS]          = {nullptr,      binary,   PREC_TERM};
    rules[TOKEN_SEMICOLON]     = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_SLASH]         = {nullptr,      binary,   PREC_FACTOR};
    rules[TOKEN_STAR]          = {nullptr,      binary,   PREC_FACTOR};
    rules[TOKEN_NOT]           = {  unary,     nullptr,   PREC_NONE};
    rules[TOKEN_NOT_EQUAL]     = {nullptr,      binary,   PREC_EQUALITY};
    rules[TOKEN_EQUAL]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_EQUAL_EQUAL]   = {nullptr,      binary,   PREC_EQUALITY};
    rules[TOKEN_GREATER]       = {nullptr,      binary,   PREC_COMPARISON};
    rules[TOKEN_GREATER_EQUAL] = {nullptr,      binary,   PREC_COMPARISON};
    rules[TOKEN_LESS]          = {nullptr,      binary,   PREC_COMPARISON};
    rules[TOKEN_LESS_EQUAL]    = {nullptr,      binary,   PREC_COMPARISON};
    rules[TOKEN_IDENTIFIER]    = {variable,   variable,   PREC_NONE};
    rules[TOKEN_STRING]        = {string,      nullptr,   PREC_NONE};
    rules[TOKEN_NUMBER_INT]    = {numberInt,   nullptr,   PREC_NONE};
    rules[TOKEN_NUMBER_FLOAT]  = {numberFloat, nullptr,   PREC_NONE};
    rules[TOKEN_AND]           = {nullptr,        and_,    PREC_AND};
    rules[TOKEN_CLASS]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_ELSE]          = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_FALSE]         = {literal,     nullptr,   PREC_NONE};
    rules[TOKEN_FOR]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_FUNC]          = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_IF]            = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_NIL]           = {literal,     nullptr,   PREC_NONE};
    rules[TOKEN_OR]            = {nullptr,         or_,     PREC_OR};
    rules[TOKEN_TERNARY]       = {nullptr,     ternary,PREC_TERNARY};
    rules[TOKEN_COLON]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_PRINT]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_RETURN]        = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_SUPER]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_THIS]          = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_TRUE]          = {literal,     nullptr,   PREC_NONE};
    rules[TOKEN_VAR]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_FLOAT]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_INT]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_STR]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_BOOL]          = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_CONST]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_WHILE]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_BREAK]         = {breakError,breakError,  PREC_NONE};
    rules[TOKEN_CONTINUE]      = {continueError,continueError,PREC_NONE};
    rules[TOKEN_ERROR]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_EOF]           = {nullptr,     nullptr,   PREC_NONE};
}
