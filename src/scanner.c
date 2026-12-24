/*
 * Jsonnet text blocks (`|||`) and verbatim string bodies, following
 * https://jsonnet.org/ref/spec.html#lexing. The scanner keeps no state.
 */
#include "tree_sitter/parser.h"

enum TokenType {
    STRING_START,
    STRING_CONTENT,
    STRING_END,
    VERBATIM_SINGLE_CONTENT,
    VERBATIM_DOUBLE_CONTENT,
    ERROR_SENTINEL,
};

/* Longest text block indentation that is recognized. ~keep */
#define MAX_INDENT 1024

static void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static void skip(TSLexer *lexer) { lexer->advance(lexer, true); }

static bool is_blank(int32_t c) { return c == ' ' || c == '\t'; }

static bool is_space(int32_t c) { return is_blank(c) || c == '\r' || c == '\n'; }

static bool consume_bars(TSLexer *lexer) {
    for (int i = 0; i < 3; i++) {
        if (lexer->lookahead != '|') {
            return false;
        }
        advance(lexer);
    }
    return true;
}

static bool scan_start(TSLexer *lexer) {
    while (is_space(lexer->lookahead)) {
        skip(lexer);
    }
    if (!consume_bars(lexer)) {
        return false;
    }
    if (lexer->lookahead == '-') {
        advance(lexer);
    }
    return true;
}

/*
 * The first non-empty line sets the indentation. Every later line either is empty, starts with that indentation,
 * or is the terminator: optional blanks followed by `|||`. The content ends before the terminator line.
 */
static bool scan_content(TSLexer *lexer) {
    int32_t indent[MAX_INDENT];
    unsigned width = 0;

    while (is_blank(lexer->lookahead) || lexer->lookahead == '\r') {
        advance(lexer);
    }
    if (lexer->lookahead != '\n') {
        return false;
    }
    while (lexer->lookahead == '\n' || lexer->lookahead == '\r') {
        advance(lexer);
    }
    while (is_blank(lexer->lookahead)) {
        if (width == MAX_INDENT) {
            return false;
        }
        indent[width++] = lexer->lookahead;
        advance(lexer);
    }
    if (width == 0) {
        return false;
    }

    for (;;) {
        while (lexer->lookahead != '\n') {
            if (lexer->eof(lexer)) {
                return false;
            }
            advance(lexer);
        }
        while (lexer->lookahead == '\n' || lexer->lookahead == '\r') {
            advance(lexer);
        }
        lexer->mark_end(lexer);

        unsigned matched = 0;
        while (matched < width && lexer->lookahead == indent[matched]) {
            advance(lexer);
            matched++;
        }
        if (matched < width) {
            while (is_blank(lexer->lookahead)) {
                advance(lexer);
            }
            return consume_bars(lexer);
        }
    }
}

static bool scan_end(TSLexer *lexer) {
    while (is_space(lexer->lookahead)) {
        skip(lexer);
    }
    return consume_bars(lexer);
}

/* A doubled quote stands for one quote character; a single one closes the string. */
static bool scan_verbatim(TSLexer *lexer, int32_t quote) {
    bool has_content = false;
    while (!lexer->eof(lexer)) {
        if (lexer->lookahead == quote) {
            lexer->mark_end(lexer);
            advance(lexer);
            if (lexer->lookahead != quote) {
                return has_content;
            }
        }
        advance(lexer);
        has_content = true;
    }
    lexer->mark_end(lexer);
    return has_content;
}

void *tree_sitter_jsonnet_external_scanner_create(void) { return NULL; }

void tree_sitter_jsonnet_external_scanner_destroy(void *payload) {}

unsigned tree_sitter_jsonnet_external_scanner_serialize(void *payload, char *buffer) { return 0; }

void tree_sitter_jsonnet_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {}

bool tree_sitter_jsonnet_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    /* Every symbol is valid during error recovery; leave that to the internal lexer. */
    if (valid_symbols[ERROR_SENTINEL]) {
        return false;
    }
    if (valid_symbols[VERBATIM_SINGLE_CONTENT]) {
        lexer->result_symbol = VERBATIM_SINGLE_CONTENT;
        return scan_verbatim(lexer, '\'');
    }
    if (valid_symbols[VERBATIM_DOUBLE_CONTENT]) {
        lexer->result_symbol = VERBATIM_DOUBLE_CONTENT;
        return scan_verbatim(lexer, '"');
    }
    if (valid_symbols[STRING_CONTENT]) {
        lexer->result_symbol = STRING_CONTENT;
        return scan_content(lexer);
    }
    if (valid_symbols[STRING_END]) {
        lexer->result_symbol = STRING_END;
        return scan_end(lexer);
    }
    if (valid_symbols[STRING_START]) {
        lexer->result_symbol = STRING_START;
        return scan_start(lexer);
    }
    return false;
}
