#include <stdio.h>
#include <stdlib.h>
#include <cinttypes>
#include <cstdint>

#include "chunk.hpp"
#include "debug.hpp"
#include "fanc_common.hpp"
#include "compiler.hpp"
#include "scanner.hpp"
#include "vm.hpp"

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
Chunk* compilingChunk = nullptr;

ParseRule rules[TOKEN_TYPE_AMOUNT] = {};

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

static void expression();
static ParseRule* getRule(TokenType type);
static void parsePrecedence(Precedence precedence);
static void endCompiler();

bool compile(const char *source, Chunk *chunk){
    initRules();
    initScanner(source);
    compilingChunk = chunk;
    advance();
    expression();
    consume(TOKEN_EOF, "Expected end of expression.");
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
    rules[TOKEN_IDENTIFIER]    = {nullptr,     nullptr,   PREC_NONE};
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

static void expression() {
    parsePrecedence(PREC_ASSIGNMENT);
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
