#include "scanner.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>

Scanner scanner;

static UTFLevel getUTF(const char c) {
    if      ((c & 0x80) == 0x00) return ASCII;
    else if ((c & 0xC0) == 0x80) return  UTF8;
    else if ((c & 0xE0) == 0xC0) return UTF16;
    else if ((c & 0xEF) == 0xE0) return UTF24;
    else if ((c & 0xF8) == 0xF0) return UTF32;

    return INVALID;
}

void initScanner(const char *source){
    scanner.start = source;
    scanner.current = source;
    scanner.previous = source;
}

static char advance(){
    scanner.current++;
    return scanner.current[-1];
}

static bool isAtEnd() {
    return *scanner.current == '\0';
}

static char peek(){
    return *scanner.current;
}

static char peekNext(){
    if (isAtEnd()) return '\0';
    return scanner.current[1];
}

static bool nextCharIs(char expected){
    if (isAtEnd()) return false;
    if (*scanner.current != expected) return false;
    scanner.current++;
    return true;
}

static bool isAlpha(const char c) {
    return  (getUTF(c) != ASCII)    || // only need to worry about checking ASCII characters
            (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
             c == '_';
}

static bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

static Token makeToken(TokenType type){
    return Token(type, scanner.start, (int)(scanner.current - scanner.start), scanner.line);
}

static Token makeStrToken(TokenType type, uint32_t strLength){
    return Token(type, strLength, scanner.start, (int)(scanner.current - scanner.start), scanner.line);
}

static Token errorToken(const char* message){
    return Token(TOKEN_ERROR, message, (int)strlen(message), scanner.line);
}

static void skipWhitespace(){
    for (;;){
        char c = peek();
        switch(c){
            case ' ':
            case '\r':
            case '\t':
                advance();
                break;
            case '\n':
                scanner.line++;
                advance();
                break;
            case '/': // checking for comments like these
                if (peekNext() == '/'){
                    while (peek() != '\n' && !isAtEnd()) advance();
                }
                else return; // no longer whitespace or a comment
                break;
            case '#': // valid comments as well
                while (peek() != '\n' && !isAtEnd()) advance();
                break;
            default:
                return;
        }
    }
}

static Token string(){

    uint32_t strLength = 0;
    bool isUTF = false;

    while (peek() != '"' && !isAtEnd()){
        if (peek() == '\n') {scanner.line++; strLength++;}

        else if (peek() == '[') {advance(); return makeToken(TOKEN_FORMAT_STRING);}
        else if (!isUTF && getUTF(peek()) != ASCII) isUTF = true;
        else if (isUTF && getUTF(peek()) == ASCII) strLength += 2; // count previous utf and current char
        else strLength++;

        advance();
    }

    if (isAtEnd()) return errorToken("Unterminated string!");

    advance(); // gets rid of closing quote

    return makeStrToken(TOKEN_STRING, strLength);
}

static Token number(){
    while (isDigit(peek())) advance();

    if (peek() == '.' && isDigit(peekNext())){
        advance();

        while (isDigit(peek())) advance();
        return makeToken(TOKEN_NUMBER_FLOAT);
    }

    return makeToken(TOKEN_NUMBER_INT);
}

static TokenType checkKeyword(uint8_t start, uint8_t length, const char* rest, const TokenType type){

    if (scanner.current - scanner.start == start + length
        &&
        memcmp(scanner.start + start, rest, length) == 0){

        return type;
    }
    
    return TOKEN_IDENTIFIER;
}

static TokenType identifierType() {

    switch (scanner.start[0]) {
        case 'a': return checkKeyword(1, 2, "nd", TOKEN_AND);
        case 'b': {
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'r': return checkKeyword(2, 3, "eak", TOKEN_BREAK);
                    case 'o': return checkKeyword(2, 2, "ol", TOKEN_BOOL);
                }
            }
            break;
        }
        case 'c': {
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'l': return checkKeyword(2, 3, "ass", TOKEN_CLASS);
                    case 'o': {
                        if (scanner.start[2] != 'n') break;
                        
                        switch (scanner.start[3]) {
                            case 's': return checkKeyword(4, 1, "t", TOKEN_CONST);
                            case 't': return checkKeyword(4, 4, "inue", TOKEN_CONTINUE);
                        }
                    }
                }
            }
            break;
        }
        case 'e': {
            if (scanner.current - scanner.start > 1) {
                if (scanner.start[1] == 'l' && scanner.current - scanner.start > 2) {
                    switch (scanner.start[2]) {
                        case 'i': return checkKeyword(3, 1, "f", TOKEN_ELIF);
                        case 's': return checkKeyword(3, 1, "e", TOKEN_ELSE);
                    }
                }
            }
            break;
        }
        case 'f': {
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'a': return checkKeyword(2, 3, "lse", TOKEN_FALSE);
                    // uncomment when able to use Definite Assignment
                    //case 'i': return checkKeyword(2, 3, "nal", TOKEN_FINAL);
                    case 'o': return checkKeyword(2, 1, "r", TOKEN_FOR);
                    case 'u': return checkKeyword(2, 1, "n", TOKEN_FUN);
                    case 'l': return checkKeyword(2, 3, "oat", TOKEN_FLOAT);
                }
            }
            break;
        }
        case 'i': {
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'n': return checkKeyword(2, 1, "t", TOKEN_INT);
                    case 'f': return checkKeyword(2, 0, "", TOKEN_IF);
                }
            }
            break;
        }
        // uncomment once type inference is available
        //case 'l': return checkKeyword(1, 2, "et", TOKEN_LET);
        case 'n': return checkKeyword(1, 2, "il", TOKEN_NIL);
        case 'o': return checkKeyword(1, 1, "r", TOKEN_OR);
        case 'p': return checkKeyword(1, 4, "rint", TOKEN_PRINT);
        case 'r': return checkKeyword(1, 5, "eturn", TOKEN_RETURN);
        case 's': {
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'u': return checkKeyword(2, 3, "per", TOKEN_SUPER);
                    case 't': return checkKeyword(2, 1, "r", TOKEN_STR);
                }
            }
            break;
        }
        case 'v': return checkKeyword(1, 2, "ar", TOKEN_VAR);
        case 'w': return checkKeyword(1, 4, "hile", TOKEN_WHILE);
        case 't':{
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'h': return checkKeyword(2, 2, "is", TOKEN_THIS);
                    case 'r': return checkKeyword(2, 2, "ue", TOKEN_TRUE);
                }
            }
            break;
        }
    }

    return TOKEN_IDENTIFIER;
}

static Token identifier(){
    uint32_t strLength = 1; // This method is only called if there's already a valid letter

    while (isAlpha(peek()) || isDigit(peek())) {
        strLength++;
        advance();
    }
    return makeStrToken(identifierType(), strLength);
}

Token scanToken(){
    skipWhitespace();
    scanner.previous = scanner.start;
    scanner.start = scanner.current;

    if (isAtEnd()) return makeToken(TOKEN_EOF);

    char c = advance();

    while (getUTF(c) == INVALID) c = advance();

    if (isAlpha(c)) return identifier();
    if (isDigit(c)) return number();

    switch (c) {
        case '(': return makeToken(TOKEN_LEFT_PAREN);
        case ')': return makeToken(TOKEN_RIGHT_PAREN);
        case '{': return makeToken(TOKEN_LEFT_BRACE);
        case '}': return makeToken(TOKEN_RIGHT_BRACE);
        case ';': return makeToken(TOKEN_SEMICOLON);
        case ':': return makeToken(TOKEN_COLON);
        case ',': return makeToken(TOKEN_COMMA);
        case '.': return makeToken(TOKEN_DOT);
        case '?': return makeToken(TOKEN_TERNARY);

        case '-': {
            switch (peek()){
                case '=': ++scanner.current; return makeToken(TOKEN_MINUS_EQUAL);
                case '-': ++scanner.current; return makeToken(TOKEN_DECREMENT);
                default: return makeToken(TOKEN_MINUS);
            }
        }
        case '+': {
            switch (peek()){
                case '=': ++scanner.current; return makeToken(TOKEN_PLUS_EQUAL);
                case '+': ++scanner.current; return makeToken(TOKEN_INCREMENT);
                default: return makeToken(TOKEN_PLUS); printf("making plus token\n");
            }
        }

        // case for comments handled in skipWhitespace() already
        case '/': return makeToken(nextCharIs('=') ? TOKEN_SLASH_EQUAL : TOKEN_SLASH);
        case '*': return makeToken(nextCharIs('=') ? TOKEN_STAR_EQUAL : TOKEN_STAR);

        case '!': return makeToken(nextCharIs('=') ? TOKEN_NOT_EQUAL : TOKEN_NOT);
        case '=': return makeToken(nextCharIs('=') ? TOKEN_EQUAL_EQUAL : TOKEN_EQUAL);
        case '<': return makeToken(nextCharIs('=') ? TOKEN_LESS_EQUAL : TOKEN_LESS);
        case '>': return makeToken(nextCharIs('=') ? TOKEN_GREATER_EQUAL : TOKEN_GREATER);

        case '&': {
            if (peek() == '&') {++scanner.current; return makeToken(TOKEN_AND);}
            break;
        }
        case '|': {
            if (peek() == '|') {++scanner.current; return makeToken(TOKEN_OR);}
            break;
        }

        case '"': return string();
    }

    return errorToken("Unexpected character.");
}
