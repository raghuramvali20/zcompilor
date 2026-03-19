/*
 * Z Language Compiler & Bytecode Interpreter
 * Direct execution with terminal I/O, no external dependencies
 * Designed for scalability: easily add new opcodes, variables, functions
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// BYTECODE INSTRUCTION SET (Core VM Operations)
// ============================================================================

typedef enum {
    // Stack & Variables
    OP_LOAD_CONST,      // Load constant: operand = value
    OP_LOAD_VAR,        // Load variable: operand = var_index
    OP_STORE_VAR,       // Store to variable: operand = var_index
    OP_POP,             // Discard top of stack
    
    // Arithmetic
    OP_ADD,             // Pop b, pop a, push a+b
    OP_SUB,             // Pop b, pop a, push a-b
    OP_MUL,             // Pop b, pop a, push a*b
    OP_DIV,             // Pop b, pop a, push a/b
    
    // Comparison
    OP_EQ,              // Pop b, pop a, push (a==b)
    OP_NEQ,             // Pop b, pop a, push (a!=b)
    OP_LT,              // Pop b, pop a, push (a<b)
    OP_GT,              // Pop b, pop a, push (a>b)
    OP_LTE,             // Pop b, pop a, push (a<=b)
    OP_GTE,             // Pop b, pop a, push (a>=b)
    
    // Control Flow
    OP_JUMP,            // Jump to instruction: operand = address
    OP_JUMP_IF_FALSE,   // Jump if top of stack is 0: operand = address
    OP_JUMP_IF_TRUE,    // Jump if top of stack is non-zero: operand = address
    
    // I/O
    OP_PRINT,           // Print top of stack (don't pop)
    OP_PRINT_POP,       // Print and pop top of stack
    
    // VM Control
    OP_HALT             // Stop execution
} OpCode;

typedef struct {
    OpCode op;
    int64_t operand;    // Can hold variable index, constant, jump address
} Instruction;

// ============================================================================
// LEXER / TOKENIZER
// ============================================================================

typedef enum {
    TK_EOF,
    TK_LET,
    TK_IF,
    TK_ELSE,
    TK_WHILE,
    TK_PRINT,
    TK_NUMBER,
    TK_IDENTIFIER,
    TK_LPAREN,
    TK_RPAREN,
    TK_LBRACE,
    TK_RBRACE,
    TK_SEMICOLON,
    TK_ASSIGN,
    TK_PLUS,
    TK_MINUS,
    TK_STAR,
    TK_SLASH,
    TK_EQ,
    TK_NEQ,
    TK_LT,
    TK_GT,
    TK_LTE,
    TK_GTE,
    TK_COMMA,
    TK_UNKNOWN
} TokenType;

typedef struct {
    TokenType type;
    char value[256];
    int line, col;
} Token;

typedef struct {
    Token *tokens;
    int count;
    int capacity;
    int pos;
} Lexer;

Lexer lexer;

void tokenize(const char *code) {
    lexer.capacity = 10000;
    lexer.tokens = (Token*)malloc(sizeof(Token) * lexer.capacity);
    lexer.count = 0;
    lexer.pos = 0;
    
    int line = 1, col = 1;
    int i = 0;
    
    while (code[i]) {
        // Skip whitespace
        if (isspace(code[i])) {
            if (code[i] == '\n') {
                line++;
                col = 1;
            } else {
                col++;
            }
            i++;
            continue;
        }
        
        // Skip comments
        if (code[i] == '/' && code[i+1] == '/') {
            while (code[i] && code[i] != '\n') i++;
            continue;
        }
        
        Token t;
        t.line = line;
        t.col = col;
        
        // Numbers
        if (isdigit(code[i])) {
            t.type = TK_NUMBER;
            int j = 0;
            while (isdigit(code[i])) {
                t.value[j++] = code[i++];
                col++;
            }
            t.value[j] = '\0';
        }
        // Keywords and identifiers
        else if (isalpha(code[i]) || code[i] == '_') {
            int j = 0;
            while (isalnum(code[i]) || code[i] == '_') {
                t.value[j++] = code[i++];
                col++;
            }
            t.value[j] = '\0';
            
            // Classify keyword
            if (strcmp(t.value, "let") == 0)       t.type = TK_LET;
            else if (strcmp(t.value, "if") == 0)   t.type = TK_IF;
            else if (strcmp(t.value, "else") == 0) t.type = TK_ELSE;
            else if (strcmp(t.value, "while") == 0) t.type = TK_WHILE;
            else if (strcmp(t.value, "print") == 0) t.type = TK_PRINT;
            else t.type = TK_IDENTIFIER;
        }
        // Operators and delimiters
        else if (code[i] == '+') {
            t.type = TK_PLUS;
            strcpy(t.value, "+");
            i++; col++;
        }
        else if (code[i] == '-') {
            t.type = TK_MINUS;
            strcpy(t.value, "-");
            i++; col++;
        }
        else if (code[i] == '*') {
            t.type = TK_STAR;
            strcpy(t.value, "*");
            i++; col++;
        }
        else if (code[i] == '/') {
            t.type = TK_SLASH;
            strcpy(t.value, "/");
            i++; col++;
        }
        else if (code[i] == '=' && code[i+1] == '=') {
            t.type = TK_EQ;
            strcpy(t.value, "==");
            i += 2; col += 2;
        }
        else if (code[i] == '!' && code[i+1] == '=') {
            t.type = TK_NEQ;
            strcpy(t.value, "!=");
            i += 2; col += 2;
        }
        else if (code[i] == '<' && code[i+1] == '=') {
            t.type = TK_LTE;
            strcpy(t.value, "<=");
            i += 2; col += 2;
        }
        else if (code[i] == '>' && code[i+1] == '=') {
            t.type = TK_GTE;
            strcpy(t.value, ">=");
            i += 2; col += 2;
        }
        else if (code[i] == '=') {
            t.type = TK_ASSIGN;
            strcpy(t.value, "=");
            i++; col++;
        }
        else if (code[i] == '<') {
            t.type = TK_LT;
            strcpy(t.value, "<");
            i++; col++;
        }
        else if (code[i] == '>') {
            t.type = TK_GT;
            strcpy(t.value, ">");
            i++; col++;
        }
        else if (code[i] == '(') {
            t.type = TK_LPAREN;
            strcpy(t.value, "(");
            i++; col++;
        }
        else if (code[i] == ')') {
            t.type = TK_RPAREN;
            strcpy(t.value, ")");
            i++; col++;
        }
        else if (code[i] == '{') {
            t.type = TK_LBRACE;
            strcpy(t.value, "{");
            i++; col++;
        }
        else if (code[i] == '}') {
            t.type = TK_RBRACE;
            strcpy(t.value, "}");
            i++; col++;
        }
        else if (code[i] == ';') {
            t.type = TK_SEMICOLON;
            strcpy(t.value, ";");
            i++; col++;
        }
        else if (code[i] == ',') {
            t.type = TK_COMMA;
            strcpy(t.value, ",");
            i++; col++;
        }
        else {
            i++; col++;
            continue;
        }
        
        if (lexer.count >= lexer.capacity) {
            lexer.capacity *= 2;
            lexer.tokens = (Token*)realloc(lexer.tokens, sizeof(Token) * lexer.capacity);
        }
        lexer.tokens[lexer.count++] = t;
    }
    
    Token eof;
    eof.type = TK_EOF;
    strcpy(eof.value, "EOF");
    lexer.tokens[lexer.count++] = eof;
}

Token peek() {
    if (lexer.pos >= lexer.count) {
        Token t;
        t.type = TK_EOF;
        return t;
    }
    return lexer.tokens[lexer.pos];
}

Token advance() {
    Token t = peek();
    if (lexer.pos < lexer.count) lexer.pos++;
    return t;
}

void expect(TokenType expected) {
    Token t = peek();
    if (t.type != expected) {
        fprintf(stderr, "Error at line %d: Expected token, got %s\n", t.line, t.value);
        exit(1);
    }
    advance();
}

// ============================================================================
// BYTECODE COMPILER (Parser + Code Generator)
// ============================================================================

typedef struct {
    Instruction *code;
    int count;
    int capacity;
} BytecodeBuffer;

BytecodeBuffer bytecode;

typedef struct {
    char *names;        // Variable names (space-separated)
    int *indices;       // Maps variable name hash to storage index
    int count;
    int capacity;
} VariableTable;

VariableTable var_table;

void bytecode_init() {
    bytecode.capacity = 10000;
    bytecode.code = (Instruction*)malloc(sizeof(Instruction) * bytecode.capacity);
    bytecode.count = 0;
}

void emit(OpCode op, int64_t operand) {
    if (bytecode.count >= bytecode.capacity) {
        bytecode.capacity *= 2;
        bytecode.code = (Instruction*)realloc(bytecode.code, sizeof(Instruction) * bytecode.capacity);
    }
    bytecode.code[bytecode.count].op = op;
    bytecode.code[bytecode.count].operand = operand;
    bytecode.count++;
}

int get_or_create_var(const char *name) {
    // Simple linear search (can be optimized with hash table)
    static int var_counter = 0;
    
    // Check if exists
    if (var_table.names) {
        char *search = var_table.names;
        for (int i = 0; i < var_table.count; i++) {
            if (strcmp(search, name) == 0) {
                return i;
            }
            search += strlen(search) + 1;
        }
    }
    
    // Create new variable
    if (var_table.count == 0) {
        var_table.capacity = 100;
        var_table.names = (char*)malloc(var_table.capacity);
        var_table.indices = (int*)malloc(sizeof(int) * 100);
    }
    
    int var_index = var_table.count;
    var_table.indices[var_index] = var_counter++;
    
    // Append name
    int used = 0;
    char *p = var_table.names;
    for (int i = 0; i < var_table.count; i++) {
        used += strlen(p) + 1;
        p += strlen(p) + 1;
    }
    
    int name_len = strlen(name);
    if (used + name_len + 1 >= var_table.capacity) {
        var_table.capacity *= 2;
        var_table.names = (char*)realloc(var_table.names, var_table.capacity);
    }
    
    strcpy(var_table.names + used, name);
    var_table.count++;
    
    return var_index;
}

// Forward declarations
void parse_statement();
void parse_expression();

void parse_primary() {
    Token t = advance();
    
    if (t.type == TK_NUMBER) {
        int64_t val = atoll(t.value);
        emit(OP_LOAD_CONST, val);
    }
    else if (t.type == TK_IDENTIFIER) {
        int var_idx = get_or_create_var(t.value);
        emit(OP_LOAD_VAR, var_idx);
    }
    else if (t.type == TK_LPAREN) {
        parse_expression();
        expect(TK_RPAREN);
    }
    else {
        fprintf(stderr, "Error: Unexpected token '%s'\n", t.value);
        exit(1);
    }
}

void parse_factor() {
    parse_primary();
}

void parse_term() {
    parse_factor();
    while (peek().type == TK_STAR || peek().type == TK_SLASH) {
        Token op = advance();
        parse_factor();
        
        if (op.type == TK_STAR) emit(OP_MUL, 0);
        else if (op.type == TK_SLASH) emit(OP_DIV, 0);
    }
}

void parse_additive() {
    parse_term();
    while (peek().type == TK_PLUS || peek().type == TK_MINUS) {
        Token op = advance();
        parse_term();
        
        if (op.type == TK_PLUS) emit(OP_ADD, 0);
        else if (op.type == TK_MINUS) emit(OP_SUB, 0);
    }
}

void parse_comparison() {
    parse_additive();
    while (peek().type == TK_EQ || peek().type == TK_NEQ ||
           peek().type == TK_LT || peek().type == TK_GT ||
           peek().type == TK_LTE || peek().type == TK_GTE) {
        Token op = advance();
        parse_additive();
        
        if (op.type == TK_EQ)  emit(OP_EQ, 0);
        else if (op.type == TK_NEQ) emit(OP_NEQ, 0);
        else if (op.type == TK_LT)  emit(OP_LT, 0);
        else if (op.type == TK_GT)  emit(OP_GT, 0);
        else if (op.type == TK_LTE) emit(OP_LTE, 0);
        else if (op.type == TK_GTE) emit(OP_GTE, 0);
    }
}

void parse_expression() {
    parse_comparison();
}

void parse_print_statement() {
    expect(TK_PRINT);
    expect(TK_LPAREN);
    parse_expression();
    expect(TK_RPAREN);
    expect(TK_SEMICOLON);
    emit(OP_PRINT_POP, 0);
}

void parse_let_statement() {
    expect(TK_LET);
    Token name_token = advance();
    if (name_token.type != TK_IDENTIFIER) {
        fprintf(stderr, "Error: Expected identifier\n");
        exit(1);
    }
    
    int var_idx = get_or_create_var(name_token.value);
    
    expect(TK_ASSIGN);
    parse_expression();
    expect(TK_SEMICOLON);
    emit(OP_STORE_VAR, var_idx);
}

void parse_if_statement() {
    expect(TK_IF);
    expect(TK_LPAREN);
    parse_expression();
    expect(TK_RPAREN);
    
    emit(OP_JUMP_IF_FALSE, -1);  // Placeholder
    int jump_addr = bytecode.count - 1;
    
    expect(TK_LBRACE);
    while (peek().type != TK_RBRACE && peek().type != TK_EOF) {
        parse_statement();
    }
    expect(TK_RBRACE);
    
    // Patch jump address
    bytecode.code[jump_addr].operand = bytecode.count;
    
    // Optional else
    if (peek().type == TK_ELSE) {
        advance();
        expect(TK_LBRACE);
        while (peek().type != TK_RBRACE && peek().type != TK_EOF) {
            parse_statement();
        }
        expect(TK_RBRACE);
    }
}

void parse_while_statement() {
    expect(TK_WHILE);
    expect(TK_LPAREN);
    
    int loop_start = bytecode.count;
    parse_expression();
    expect(TK_RPAREN);
    
    emit(OP_JUMP_IF_FALSE, -1);  // Placeholder
    int jump_addr = bytecode.count - 1;
    
    expect(TK_LBRACE);
    while (peek().type != TK_RBRACE && peek().type != TK_EOF) {
        parse_statement();
    }
    expect(TK_RBRACE);
    
    emit(OP_JUMP, loop_start);
    
    // Patch exit jump
    bytecode.code[jump_addr].operand = bytecode.count;
}

void parse_assignment() {
    Token name_token = advance(); // Consume the identifier
    
    // Check if the variable exists or create it
    int var_idx = get_or_create_var(name_token.value);
    
    expect(TK_ASSIGN);
    parse_expression();
    expect(TK_SEMICOLON);
    
    emit(OP_STORE_VAR, var_idx);
}

void parse_statement() {
    if (peek().type == TK_EOF) return;
    
    if (peek().type == TK_LET) {
        parse_let_statement();
    }
    else if (peek().type == TK_PRINT) {
        parse_print_statement();
    }
    else if (peek().type == TK_IF) {
        parse_if_statement();
    }
    else if (peek().type == TK_WHILE) {
        parse_while_statement();
    }
    else if (peek().type == TK_IDENTIFIER) {
        parse_assignment();
    }
    else {
        fprintf(stderr, "Error at line %d: Unexpected statement starting with '%s'\n", peek().line, peek().value);
        exit(1);
    }
}

void parse_program() {
    while (peek().type != TK_EOF) {
        parse_statement();
    }
    emit(OP_HALT, 0);
}

// ============================================================================
// BYTECODE VIRTUAL MACHINE
// ============================================================================

typedef struct {
    int64_t *stack;
    int sp;
    int capacity;
    
    int64_t *variables;
    int var_count;
    
    int pc;             // Program counter
} VM;

VM vm;

void vm_init(int var_count) {
    vm.capacity = 10000;
    vm.stack = (int64_t*)malloc(sizeof(int64_t) * vm.capacity);
    vm.sp = 0;
    vm.pc = 0;
    
    vm.var_count = var_count;
    vm.variables = (int64_t*)calloc(var_count, sizeof(int64_t));
}

void vm_push(int64_t val) {
    if (vm.sp >= vm.capacity) {
        vm.capacity *= 2;
        vm.stack = (int64_t*)realloc(vm.stack, sizeof(int64_t) * vm.capacity);
    }
    vm.stack[vm.sp++] = val;
}

int64_t vm_pop() {
    if (vm.sp <= 0) {
        fprintf(stderr, "Runtime error: Stack underflow\n");
        exit(1);
    }
    return vm.stack[--vm.sp];
}

int64_t vm_peek() {
    if (vm.sp <= 0) return 0;
    return vm.stack[vm.sp - 1];
}

void vm_execute() {
    while (vm.pc < bytecode.count) {
        Instruction instr = bytecode.code[vm.pc];
        
        switch (instr.op) {
            case OP_LOAD_CONST:
                vm_push(instr.operand);
                break;
            
            case OP_LOAD_VAR:
                if (instr.operand >= vm.var_count) {
                    fprintf(stderr, "Runtime error: Invalid variable index\n");
                    exit(1);
                }
                vm_push(vm.variables[instr.operand]);
                break;
            
            case OP_STORE_VAR:
                if (instr.operand >= vm.var_count) {
                    fprintf(stderr, "Runtime error: Invalid variable index\n");
                    exit(1);
                }
                vm.variables[instr.operand] = vm_pop();
                break;
            
            case OP_POP:
                vm_pop();
                break;
            
            case OP_ADD:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a + b);
                }
                break;
            
            case OP_SUB:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a - b);
                }
                break;
            
            case OP_MUL:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a * b);
                }
                break;
            
            case OP_DIV:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    if (b == 0) {
                        fprintf(stderr, "Runtime error: Division by zero\n");
                        exit(1);
                    }
                    vm_push(a / b);
                }
                break;
            
            case OP_EQ:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a == b ? 1 : 0);
                }
                break;
            
            case OP_NEQ:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a != b ? 1 : 0);
                }
                break;
            
            case OP_LT:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a < b ? 1 : 0);
                }
                break;
            
            case OP_GT:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a > b ? 1 : 0);
                }
                break;
            
            case OP_LTE:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a <= b ? 1 : 0);
                }
                break;
            
            case OP_GTE:
                {
                    int64_t b = vm_pop();
                    int64_t a = vm_pop();
                    vm_push(a >= b ? 1 : 0);
                }
                break;
            
            case OP_JUMP:
                vm.pc = (int)instr.operand - 1;  // -1 because we increment at end
                break;
            
            case OP_JUMP_IF_FALSE:
                if (vm_pop() == 0) {
                    vm.pc = (int)instr.operand - 1;
                }
                break;
            
            case OP_JUMP_IF_TRUE:
                if (vm_pop() != 0) {
                    vm.pc = (int)instr.operand - 1;
                }
                break;
            
            case OP_PRINT:
                printf("%lld", vm_peek());
                break;
            
            case OP_PRINT_POP:
                printf("%lld\n", vm_pop());
                break;
            
            case OP_HALT:
                return;
        }
        
        vm.pc++;
    }
}

// ============================================================================
// MAIN - Z Language Compiler & Interpreter
// ============================================================================

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Z Language Compiler & Bytecode Interpreter\n");
        printf("Usage: zcc <program.z>\n");
        printf("\nDesigned for scalability: add new opcodes without rewriting VM\n");
        return 1;
    }
    
    const char *input_file = argv[1];
    
    // Read source file
    FILE *f = fopen(input_file, "r");
    if (!f) {
        fprintf(stderr, "Error: Cannot open file '%s'\n", input_file);
        return 1;
    }
    
    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    char *source = (char*)malloc(file_size + 1);
    fread(source, 1, file_size, f);
    source[file_size] = '\0';
    fclose(f);
    
    printf("[Compile] %s\n", input_file);
    
    // Compile: Tokenize → Parse → Generate Bytecode
    tokenize(source);
    bytecode_init();
    parse_program();
    
    printf("[Execute]\n");
    
    // Execute: Initialize VM → Run bytecode
    vm_init(var_table.count);
    vm_execute();
    
    printf("\n[OK] Program completed\n");
    
    // Cleanup
    free(source);
    free(lexer.tokens);
    free(bytecode.code);
    free(vm.stack);
    free(vm.variables);
    if (var_table.names) free(var_table.names);
    if (var_table.indices) free(var_table.indices);
    
    return 0;
}