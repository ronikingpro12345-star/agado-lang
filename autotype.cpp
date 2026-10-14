#include "autotype.hpp"
#include <cctype>
#include <cmath>
#include <climits>
#include <cstdlib>

using namespace std;

// Helper: Check if a string is a valid numeric literal
static bool is_numeric_literal(const string& s, bool& has_dot, bool& has_float_suffix) {
    if (s.empty()) return false;
    has_dot = false;
    has_float_suffix = false;

    size_t start = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    if (start == s.size()) return false;

    for (size_t i = start; i < s.size(); i++) {
        if (s[i] == '.') {
            if (has_dot) return false; // Multiple dots
            has_dot = true;
        } else if ((s[i] == 'f' || s[i] == 'F') && i + 1 == s.size() && has_dot) {
            has_float_suffix = true;
        } else if (!isdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
    }
    return true;
}

// 1. Single-Token Auto-Type Knower
string infer_type(const string& token) {
    if (token.empty()) return "int";

    // Boolean literals
    if (token == "true" || token == "false") {
        return "bool";
    }

    // String literals ("...")
    if (token.size() >= 2 && token.front() == '"' && token.back() == '"') {
        return "string";
    }

    // Char literals ('a')
    if (token.size() >= 3 && token.front() == '\'' && token.back() == '\'') {
        return "char";
    }

    // Numeric literals
    bool has_dot = false;
    bool has_float_suffix = false;
    if (is_numeric_literal(token, has_dot, has_float_suffix)) {
        if (has_float_suffix) return "float";
        if (has_dot) return "double";

        // Check if integer overflows 32-bit int -> promote to longlong
        try {
            long long val = stoll(token);
            if (val > INT_MAX || val < INT_MIN) {
                return "longlong";
            }
        } catch (...) {
            return "double";
        }
        return "int";
    }

    // Default fallback
    return "int";
}

// 2. Multi-Token Expression Auto-Type Knower
string infer_expression_type(
    const vector<string>& tokens,
    int start,
    int end,
    const unordered_map<string, string>& var_type
){
    bool seen_double = false;
    bool seen_float = false;
    bool seen_longlong = false;

    for (int i = start; i <= end && i < (int)tokens.size(); i++) {
        const string& tok = tokens[i];
        if (tok == ";") break;

        // Comparison or logical operators force bool result
        if (tok == "==" || tok == "!=" || tok == "<" || tok == ">" ||
            tok == "<=" || tok == ">=" || tok == "&&" || tok == "||") {
            return "bool";
        }

        // Check if token is a known variable
        auto it = var_type.find(tok);
        string t = (it != var_type.end()) ? it->second : infer_type(tok);

        if (t == "string" && i == start) return "string";
        if (t == "char" && i == start) return "char";
        if (t == "bool" && start == end) return "bool";
        if (t == "double") seen_double = true;
        if (t == "float") seen_float = true;
        if (t == "longlong") seen_longlong = true;
    }

    if (seen_double) return "double";
    if (seen_float) return "float";
    if (seen_longlong) return "longlong";
    return "int";
}

// 3. AST Node Auto-Type Knower
string infer_ast_type(
    ASTNode* node,
    double evaluated_val,
    const unordered_map<string, string>& var_type
){
    if (!node) return "int";

    if (dynamic_cast<StringNode*>(node)) return "string";
    if (dynamic_cast<BoolNode*>(node)) return "bool";

    // If assigning from an existing variable, inherit its type
    if (auto v = dynamic_cast<VariableNode*>(node)) {
        auto it = var_type.find(v->name);
        if (it != var_type.end()) return it->second;
    }

    // If binary operation uses comparison/logical operators, infer bool
    if (auto b = dynamic_cast<BinaryNode*>(node)) {
        if (b->op == "==" || b->op == "!=" || b->op == "<" || b->op == ">" ||
            b->op == "<=" || b->op == ">=" || b->op == "&&" || b->op == "||") {
            return "bool";
        }
    }

    // Numeric distinction: check decimal remainder and 32-bit bounds
    if (evaluated_val == floor(evaluated_val)) {
        if (evaluated_val > INT_MAX || evaluated_val < INT_MIN) {
            return "longlong";
        }
        return "int";
    }

    return "double";
}