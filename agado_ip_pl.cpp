// AGADO Virtual Machine Entry Point
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "ast.hpp"
#include "bytecode.hpp"

using namespace std;

static void free_ast(ASTNode* node) {
    if (!node) return;

    switch (node->type) {
        case NodeType::Program: {
            auto* n = static_cast<ProgramNode*>(node);
            for (auto* s : n->statements) free_ast(s);
            break;
        }
        case NodeType::Block: {
            auto* n = static_cast<BlockNode*>(node);
            for (auto* s : n->statements) free_ast(s);
            break;
        }
        case NodeType::Unary:
            free_ast(static_cast<UnaryNode*>(node)->child);
            break;
        case NodeType::Binary: {
            auto* n = static_cast<BinaryNode*>(node);
            free_ast(n->left);
            free_ast(n->right);
            break;
        }
        case NodeType::Call: {
            auto* n = static_cast<CallNode*>(node);
            for (auto* a : n->args) free_ast(a);
            break;
        }
        case NodeType::Declare:
            free_ast(static_cast<DeclareNode*>(node)->value);
            break;
        case NodeType::Assign:
            free_ast(static_cast<AssignNode*>(node)->value);
            break;
        case NodeType::Output: {
            auto* n = static_cast<OutputNode*>(node);
            for (auto* e : n->exprs) free_ast(e);
            break;
        }
        case NodeType::Return:
            free_ast(static_cast<ReturnNode*>(node)->expr);
            break;
        case NodeType::If: {
            auto* n = static_cast<IfNode*>(node);
            free_ast(n->condition);
            free_ast(n->body);
            free_ast(n->elseBody);
            break;
        }
        case NodeType::While: {
            auto* n = static_cast<WhileNode*>(node);
            free_ast(n->condition);
            free_ast(n->body);
            break;
        }
        case NodeType::For: {
            auto* n = static_cast<ForNode*>(node);
            free_ast(n->init);
            free_ast(n->cond);
            free_ast(n->step);
            free_ast(n->body);
            break;
        }
        case NodeType::Function:
            free_ast(static_cast<FunctionNode*>(node)->body);
            break;
        case NodeType::ListLiteral: {
            auto* n = static_cast<ListLiteralNode*>(node);
            for (auto* e : n->elements) free_ast(e);
            break;
        }
        case NodeType::ListIndex:
            free_ast(static_cast<ListIndexNode*>(node)->index);
            break;
        case NodeType::ListAssign: {
            auto* n = static_cast<ListAssignNode*>(node);
            free_ast(n->index);
            free_ast(n->value);
            break;
        }
        default:
            break;
    }

    delete node;
}

int main(int argc, char* argv[]) {
    string filename;
    if (argc > 1) {
        filename = argv[1];
    } else {
        cerr << "Enter file name (without extension): ";
        if (!(cin >> filename)) return 0;
        filename += ".agd";
    }

    ifstream fin(filename);
    if (!fin) {
        cerr << "Error: Cannot open file '" << filename << "'\n";
        return 1;
    }

    // 1. Tokenize using the shared ast.cpp tokenizer (supports // comments, tabs, CR)
    vector<string> global_tokens;
    string line;
    while (getline(fin, line)) {
        if (!line.empty()) tokenizeLine(line, global_tokens);
    }
    fin.close();

    if (global_tokens.empty()) {
        cerr << "File is empty or contains only comments: " << filename << "\n";
        return 0;
    }

    // 2. Parse the AST
    ASTParser parser;
    ProgramNode* ast_root = parser.parseProgram(global_tokens);
    if (!ast_root) {
        cerr << "Syntax Error: Failed to parse AST.\n";
        return 1;
    }

    // 3. Compile AST -> Standalone Bytecode Image
    BytecodeCompiler bc_compiler;
    if (!bc_compiler.compileProgram(ast_root, filename)) {
        free_ast(ast_root);
        cerr << "Compilation aborted due to errors.\n";
        return 1;
    }

    // 4. Destroy the entire AST before VM execution starts
    free_ast(ast_root);
    ast_root = nullptr;

    cerr << "[SYSTEM] AST destroyed. Running on AGADO VM ("
         << bc_compiler.code.size() << " opcodes, "
         << bc_compiler.funcs.size() << " compiled functions)\n";

    BytecodeVM vm;
    auto t1 = chrono::high_resolution_clock::now();
    vm.execute(bc_compiler);
    auto t2 = chrono::high_resolution_clock::now();

    double ms = chrono::duration<double, milli>(t2 - t1).count();
    cerr << "[BENCHMARK] Real VM Execution Time: " << ms << " ms\n";
    return 0;
}