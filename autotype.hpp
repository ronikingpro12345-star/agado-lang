#ifndef AUTOTYPE_HPP
#define AUTOTYPE_HPP

#include <string>
#include <vector>
#include <unordered_map>
#include "ast.hpp"

// 1. Infer type from a single raw token
std::string infer_type(const std::string& token);

// 2. Infer type from a token expression slice
std::string infer_expression_type(
    const std::vector<std::string>& tokens,
    int start,
    int end,
    const std::unordered_map<std::string, std::string>& var_type
);

// 3. Infer type directly from an ASTNode*
std::string infer_ast_type(
    ASTNode* node,
    double evaluated_val,
    const std::unordered_map<std::string, std::string>& var_type
);

#endif // AUTOTYPE_HPP