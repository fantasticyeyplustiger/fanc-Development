#include <stdio.h>
#include <stdlib.h>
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
    if (!parser.hadError) {
        disassembleChunk(currentChunk(), "code");
    }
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
        default: return; // Unreachable.
    }
}

static void number() {
    double value = strtod(parser.previous.start, nullptr);
    printf("Value: %f", value);
    emitConstant(value);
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
        case TOKEN_MINUS: emitByte(OP_NEGATE); break;
        default: return; // Unreachable.
    }
}

void initRules(){
    rules[TOKEN_LEFT_PAREN]    = {grouping, NULL,   PREC_NONE};
    rules[TOKEN_RIGHT_PAREN]   = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_LEFT_BRACE]    = {NULL,     NULL,   PREC_NONE}; 
    rules[TOKEN_RIGHT_BRACE]   = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_COMMA]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_DOT]           = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_MINUS]         = {unary,    binary, PREC_TERM};
    rules[TOKEN_PLUS]          = {NULL,     binary, PREC_TERM};
    rules[TOKEN_SEMICOLON]     = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_SLASH]         = {NULL,     binary, PREC_FACTOR};
    rules[TOKEN_STAR]          = {NULL,     binary, PREC_FACTOR};
    rules[TOKEN_NOT]           = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_NOT_EQUAL]     = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_EQUAL]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_EQUAL_EQUAL]   = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_GREATER]       = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_GREATER_EQUAL] = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_LESS]          = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_LESS_EQUAL]    = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_IDENTIFIER]    = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_STRING]        = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_NUMBER]        = {number,   NULL,   PREC_NONE};
    rules[TOKEN_AND]           = {NULL,     NULL,   PREC_AND};
    rules[TOKEN_CLASS]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_ELSE]          = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_FALSE]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_FOR]           = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_FUN]           = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_IF]            = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_NIL]           = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_OR]            = {NULL,     NULL,   PREC_OR};
    rules[TOKEN_PRINT]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_RETURN]        = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_SUPER]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_THIS]          = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_TRUE]          = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_VAR]           = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_WHILE]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_ERROR]         = {NULL,     NULL,   PREC_NONE};
    rules[TOKEN_EOF]           = {NULL,     NULL,   PREC_NONE};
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
