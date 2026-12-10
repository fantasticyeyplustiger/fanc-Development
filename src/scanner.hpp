#ifndef fanc_scanner
#define fanc_scanner

#include <cstdint>
#include <cstdio>

enum UTFLevel : uint8_t {
    ASCII,
    UTF8,
    UTF16,
    UTF24,
    UTF32,
    INVALID
};

enum TokenType : uint8_t {
    // Single-character tokens.
    TOKEN_LEFT_PAREN, TOKEN_RIGHT_PAREN,
    TOKEN_LEFT_BRACE, TOKEN_RIGHT_BRACE,
    TOKEN_COMMA, TOKEN_DOT, TOKEN_MINUS, TOKEN_PLUS,
    TOKEN_SEMICOLON, TOKEN_SLASH, TOKEN_STAR, TOKEN_TERNARY,
    TOKEN_COLON,
    // One or two character tokens.
    TOKEN_NOT, TOKEN_NOT_EQUAL,
    TOKEN_EQUAL, TOKEN_EQUAL_EQUAL,
    TOKEN_GREATER, TOKEN_GREATER_EQUAL,
    TOKEN_LESS, TOKEN_LESS_EQUAL,
    TOKEN_INCREMENT, TOKEN_DECREMENT,
    TOKEN_PLUS_EQUAL, TOKEN_MINUS_EQUAL,
    TOKEN_STAR_EQUAL, TOKEN_SLASH_EQUAL,
    // Literals.
    TOKEN_IDENTIFIER, TOKEN_STRING, TOKEN_NUMBER_INT, TOKEN_NUMBER_FLOAT,
    TOKEN_FORMAT_STRING, TOKEN_START_FORMAT, TOKEN_END_FORMAT,
    // Keywords.
    TOKEN_INT, TOKEN_FLOAT, TOKEN_BOOL, TOKEN_STR,
    TOKEN_FINAL, TOKEN_CONST,
    TOKEN_AND, TOKEN_CLASS, TOKEN_ELSE, TOKEN_FALSE,
    TOKEN_FOR, TOKEN_FUN, TOKEN_IF, TOKEN_ELIF, TOKEN_NIL, TOKEN_OR,
    TOKEN_PRINT, TOKEN_RETURN, TOKEN_SUPER, TOKEN_THIS,
    TOKEN_TRUE, TOKEN_VAR, TOKEN_LET, TOKEN_WHILE,
    TOKEN_BREAK, TOKEN_CONTINUE,

    TOKEN_ERROR, TOKEN_EOF
};

const uint8_t TOKEN_TYPE_AMOUNT = 62;

struct Token {
    TokenType type;
    uint32_t strLength = 0; // character length
    const char* start;
    uint32_t length;
    uint32_t line;

    Token() {}

    Token(TokenType type, const char* start, uint32_t length, uint32_t line) :
        type(type), start(start), length(length), line(line) {}

    Token(TokenType type, uint32_t strLength, const char* start, uint32_t length, uint32_t line) :
        type(type), strLength(strLength), start(start), length(length), line(line) {}
        
    void print(){
        printf("LEXEME: %.*s, LINE: %d\n", length, start, line);
    }
};

struct Scanner {
    const char* start = nullptr;
    const char* current = nullptr;
    const char* previous = nullptr;
    uint32_t line = 1;
};

extern Scanner scanner;

void initScanner(const char* source);

Token scanToken();

#endif
