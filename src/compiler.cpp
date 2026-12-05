#include <stdio.h>
#include <stdlib.h>
//#include <cinttypes>
#include <cstdint>

#include "chunk.hpp"
#include "debug.hpp"
#include "fanc_common.hpp"
#include "compiler.hpp"
#include "scanner.hpp"
#include "memory.hpp"
//#include "vm.hpp"

#ifdef DEBUG_PRINT_CODE
#include "debug.hpp"
#endif

struct Parser {
    Token current;
    Token previous;
    bool hadError = false;
    bool panicMode = false;
};

Parser parser;
Compiler* compiler = nullptr;
Chunk* compilingChunk = nullptr;

ParseRule rules[TOKEN_TYPE_AMOUNT] = {};


void LocalArray::write(Local local){
    if (capacity < count + 1){
        int oldCapacity = capacity;
        capacity = GROW_CAPACITY(oldCapacity);
        locals = GROW_ARRAY(Local, locals, oldCapacity, capacity);
    }

    locals[count] = local;
    count++;
}

void LocalArray::free(){
    FREE_ARRAY(Local, locals, capacity);
    reset();
}


static Chunk* currentChunk() {
    return compilingChunk;
}

static void errorAt(Token* token, const char* message){

    if (parser.panicMode) return;

    parser.panicMode = true;
    fprintf(stderr, "[line %d] Error", token -> line);

    if (token -> type == TOKEN_EOF) {
        fprintf(stderr, " at end");
    }
    else if (token -> type == TOKEN_ERROR) {
        // N/A
    }
    else {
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

static void advance() {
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

static void declaration();
static void varDeclaration();
static void statement();
static void printStatement();
static void expressionStatement();

static void expression();
static ParseRule* getRule(TokenType type);
static void parsePrecedence(Precedence precedence);
static uint32_t parseVariable(const char* errorMsg);
static void endCompiler();

bool compile(const char* source, Chunk* chunk, Compiler* vmCompiler){
    initRules();
    initScanner(source);
    compilingChunk = chunk;
    compiler = vmCompiler;
    advance();

    while (!nextIs(TOKEN_EOF)) declaration();

    endCompiler();
    return !parser.hadError;
}

static void emitByte(uint8_t byte) {
    currentChunk() -> write(byte, parser.previous.line);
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

static void emitReturn() {
    emitByte(OP_RETURN);
}

static void emitConstant(Value value) {
    currentChunk() -> writeConstant(value, parser.previous.line);
}

static void endCompiler() {
    emitReturn();
    #ifdef DEBUG_PRINT_CODE
    //if (!parser.hadError) {
        disassembleChunk(currentChunk(), "code");
    //}
    #endif
}

static void defineVariable(uint32_t global){

    if (global < UINT8_MAX) emitBytes(OP_DEFINE_GLOBAL, uint8_t(global));

    else if (global < UINT16_MAX) {
        emitByte(OP_DEFINE_GLOBAL_LONG);
        emitByte(uint8_t((global >> 8) & 0xFF));
        emitByte(uint8_t(global & 0xFF));
    }

    else [[unlikely]] {
        emitByte(OP_DEFINE_GLOBAL_LONG_LONG);
        emitBytes(
            uint8_t((global >> 24) & 0xFF),
            uint8_t((global >> 16) & 0xFF),
            uint8_t((global >> 8)  & 0xFF),
            uint8_t( global & 0xFF)
        );
    }
}

static void binary(){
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

static void literal() {
    switch (parser.previous.type) {
        case TOKEN_FALSE: emitByte(OP_FALSE); break;
        case TOKEN_NIL:   emitByte(OP_NIL); break;
        case TOKEN_TRUE:  emitByte(OP_TRUE); break;
        default: return; // Unreachable.
    }
}

static void numberFloat() {
    double value = strtod(parser.previous.start, nullptr);
    emitConstant(FLOAT_VAL(value));
}

static void numberInt() {
    auto value = strtol(parser.previous.start, nullptr, 10);
    emitConstant(INT_VAL((int32_t) value));
}

static void string() {
    emitConstant(
        OBJ_VAL(copyString(parser.previous.start + 1, parser.previous.length - 2, parser.previous.strLength))
    );
}

// Returns a value's address. Value is always an ObjString.
static uint32_t identifierConstant(Token* name){
    return currentChunk() ->
        writeConstant(
            OBJ_VAL(copyString(
                name -> start,
                name -> length,
                name -> strLength)),
            parser.previous.line);
}

static void namedVariable(Token name) {
    uint32_t arg = identifierConstant(&name);

    if (arg < UINT8_MAX) emitBytes(OP_GET_GLOBAL, uint8_t(arg));

    else if (arg < UINT16_MAX) {
        emitByte(OP_GET_GLOBAL_LONG);
        emitBytes(
            uint8_t((arg << 8) & 0xFF),
            uint8_t(arg & 0xFF)
        );
    }

    else [[unlikely]] {
        emitByte(OP_GET_GLOBAL_LONG_LONG);
        emitBytes(
            uint8_t((arg >> 24) & 0xFF),
            uint8_t((arg >> 16) & 0xFF),
            uint8_t((arg >> 8)  & 0xFF),
            uint8_t( arg & 0xFF)
        );
    }
    
}

static void variable() {
    namedVariable(parser.previous);
}

static void ternary() {
    // operator type is already known to be TERNARY
    // therefore expression before should be a condition
    expression();
    consume(TOKEN_COLON, "Expected ':' after first ternary expression!");
    expression();
}

static void colon() {
    printf("colon found\n");
    parsePrecedence(PREC_TERNARY);
}

static void grouping() {
    expression();
    consume(TOKEN_RIGHT_PAREN, "Expected ')' after expression!");
}

static void unary() {
    TokenType operatorType = parser.previous.type;

    // Gets operand
    parsePrecedence(PREC_UNARY);

    switch (operatorType) {
        case TOKEN_NOT:   emitByte(OP_NOT); break;
        case TOKEN_MINUS: emitByte(OP_NEGATE); break;
        default: return; // Unreachable.
    }
}

static void expression() {
    parsePrecedence(PREC_ASSIGNMENT);
}

static void synchronize() {
    parser.panicMode = false;

    while (parser.current.type != TOKEN_EOF) {
        if (parser.previous.type == TOKEN_SEMICOLON) return;

        switch (parser.previous.type) {
            case TOKEN_CLASS:
            case TOKEN_FUN:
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

static void declaration() {

    const TokenType declTypes[5] = {TOKEN_VAR, TOKEN_BOOL, TOKEN_INT, TOKEN_FLOAT, TOKEN_STR};
    const TokenType* declTypesPtr = declTypes;

    if (nextIsAny(declTypesPtr, 5)) varDeclaration();
    else statement();

    if (parser.panicMode) synchronize();
}

static void varDeclaration(){
    uint32_t global = parseVariable("Expected variable name.");

    if (nextIs(TOKEN_EQUAL)) expression();
    else emitByte(OP_NIL);

    nextIs(TOKEN_SEMICOLON);

    defineVariable(global);
}

static void statement() {
    if (nextIs(TOKEN_PRINT)) printStatement();
    else expressionStatement(); // If none of the above is true, must be an expression
}

static void expressionStatement() {
    expression();
    nextIs(TOKEN_SEMICOLON);
    emitByte(OP_POP);
}

static void printStatement() {
    expression();
    nextIs(TOKEN_SEMICOLON); // Consumes if exists, but isn't necessary
    emitByte(OP_PRINT);
}

static ParseRule* getRule(TokenType type) {
    return &rules[type];
}

void parsePrecedence(Precedence precedence) {
    advance();

    ParseFn prefixRule = getRule(parser.previous.type) -> prefix;

    if (prefixRule == nullptr){
        error("Expected expression!");
        return;
    }

    prefixRule();

    while (precedence <= getRule(parser.current.type) -> precedence){
        advance();
        ParseFn infixRule = getRule(parser.previous.type) -> infix;
        infixRule();
    }
}

uint32_t parseVariable(const char* errorMsg) {
    consume(TOKEN_IDENTIFIER, errorMsg);
    return identifierConstant(&parser.previous);
}

void initRules(){
    rules[TOKEN_LEFT_PAREN]    = {grouping,    nullptr,   PREC_NONE};
    rules[TOKEN_RIGHT_PAREN]   = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_LEFT_BRACE]    = {nullptr,     nullptr,   PREC_NONE}; 
    rules[TOKEN_RIGHT_BRACE]   = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_COMMA]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_DOT]           = {nullptr,     nullptr,   PREC_NONE};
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
    rules[TOKEN_IDENTIFIER]    = {variable,     nullptr,   PREC_NONE};
    rules[TOKEN_STRING]        = {string,      nullptr,   PREC_NONE};
    rules[TOKEN_NUMBER_INT]    = {numberInt,   nullptr,   PREC_NONE};
    rules[TOKEN_NUMBER_FLOAT]  = {numberFloat, nullptr,   PREC_NONE};
    rules[TOKEN_AND]           = {nullptr,     nullptr,   PREC_AND};
    rules[TOKEN_CLASS]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_ELSE]          = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_FALSE]         = {literal,     nullptr,   PREC_NONE};
    rules[TOKEN_FOR]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_FUN]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_IF]            = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_NIL]           = {literal,     nullptr,   PREC_NONE};
    rules[TOKEN_OR]            = {nullptr,     nullptr,   PREC_OR};
    rules[TOKEN_TERNARY]       = {nullptr,     ternary,   PREC_TERNARY};
    rules[TOKEN_COLON]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_PRINT]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_RETURN]        = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_SUPER]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_THIS]          = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_TRUE]          = {literal,     nullptr,   PREC_NONE};
    rules[TOKEN_VAR]           = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_WHILE]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_ERROR]         = {nullptr,     nullptr,   PREC_NONE};
    rules[TOKEN_EOF]           = {nullptr,     nullptr,   PREC_NONE};
}
