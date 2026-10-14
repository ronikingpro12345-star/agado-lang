#include "ast.hpp"
#include <iostream>
#include <cctype>

using namespace std;

bool ASTParser::isOperator(const string& s) {
    return
        s == "+"  || s == "-"  || s == "*"  || s == "/"  || s == "**" ||
        s == "==" || s == "!=" || s == "<"  || s == ">"  || s == "<=" ||
        s == ">=" || s == "&&" || s == "||";
}

int ASTParser::precedence(const string& op) {
    if (op == "||") return 1;
    if (op == "&&") return 2;
    if (op == "==" || op == "!=") return 3;
    if (op == "<" || op == ">" || op == "<=" || op == ">=") return 4;
    if (op == "+" || op == "-") return 5;
    if (op == "*" || op == "/") return 6;
    if (op == "**") return 7;
    return 0;
}

ASTNode* ASTParser::parse(vector<string>& tokens, int l, int r) {
    return build(tokens, l, r);
}

// Helper: Check if '(' at open_idx matches ')' at r
static bool matchingParens(const vector<string>& tokens, int open_idx, int r) {
    if (open_idx >= r || tokens[open_idx] != "(" || tokens[r] != ")") return false;
    int depth = 0;
    for (int i = open_idx; i <= r; i++) {
        if (tokens[i] == "(") depth++;
        else if (tokens[i] == ")") {
            depth--;
            if (depth == 0) return (i == r);
        }
    }
    return false;
}

void printAST(ASTNode* node, int depth = 0) {
    if (!node) return;

    for (int i = 0; i < depth; i++) cout << "  ";
    cout << node->getType() << "\n";

    if (auto b = dynamic_cast<BinaryNode*>(node)) {
        printAST(b->left, depth + 1);
        printAST(b->right, depth + 1);
    }
    if (auto p = dynamic_cast<ProgramNode*>(node)) {
        for (auto s : p->statements) printAST(s, depth + 1);
    }
    if (auto b = dynamic_cast<BlockNode*>(node)) {
        for (auto s : b->statements) printAST(s, depth + 1);
    }
    if (auto i = dynamic_cast<IfNode*>(node)) {
        printAST(i->condition, depth + 1);
        printAST(i->body, depth + 1);
    }
    if (auto w = dynamic_cast<WhileNode*>(node)) {
        printAST(w->condition, depth + 1);
        printAST(w->body, depth + 1);
    }
    if (auto f = dynamic_cast<FunctionNode*>(node)) {
        printAST(f->body, depth + 1);
    }
}

ASTNode* ASTParser::build(vector<string>& tokens, int l, int r) {
    if (l > r) return nullptr;

    // 1. Strip outer parentheses ONLY if they match each other
    while (matchingParens(tokens, l, r)) {
        l++;
        r--;
    }
    if (l > r) return nullptr;

    // 2. Find weakest top-level binary operator FIRST
    int depth = 0;
    int best = -1;

    for (int i = r; i >= l; i--) {
        if (tokens[i] == ")") { depth++; continue; }
        if (tokens[i] == "(") { depth--; continue; }
        if (depth != 0) continue;

        if (isOperator(tokens[i])) {
            // Skip unary minus at the very start of expression
            if (tokens[i] == "-" && i == l) continue;

            if (best == -1 || precedence(tokens[i]) < precedence(tokens[best])) {
                best = i;
            }
        }
    }

    if (best != -1) {
        ASTNode* left = build(tokens, l, best - 1);
        ASTNode* right = build(tokens, best + 1, r);
        return new BinaryNode(tokens[best], left, right);
    }

    // 3. Unary operators (-x or !x)
    if (l < r && (tokens[l] == "-" || tokens[l] == "!")) {
        ASTNode* child = build(tokens, l + 1, r);
        return new UnaryNode(tokens[l], child);
    }

    // 4. Function call detection: name(arg1, arg2)
    if (l < r && matchingParens(tokens, l + 1, r)) {
        vector<ASTNode*> args;
        CallNode* node = new CallNode(tokens[l], args);
        node->name = tokens[l];

        int i = l + 2;
        int start = i;
        int p_depth = 0;

        for (; i <= r; i++) {
            if (i < r && tokens[i] == "(") p_depth++;
            if (i < r && tokens[i] == ")") p_depth--;

            if ((tokens[i] == "," && p_depth == 0) || i == r) {
                if (start <= i - 1) {
                    args.push_back(build(tokens, start, i - 1));
                }
                start = i + 1;
            }
        }

        node->args = args;
        return node;
    }

    // 5. Single token (Literals & Variables)
    if (l == r) {
        string t = tokens[l];

        if (t == "true") return new BoolNode(true);
        if (t == "false") return new BoolNode(false);

        if (t.size() >= 2 && t.front() == '"' && t.back() == '"') {
            return new StringNode(t.substr(1, t.size() - 2));
        }

        bool isNumber = true;
        bool dot = false;
        int start = (t[0] == '-') ? 1 : 0;
        if ((int)t.size() == start) isNumber = false;

        for (int i = start; i < (int)t.size(); i++) {
            if (t[i] == '.') {
                if (dot) isNumber = false;
                dot = true;
            } else if (!isdigit(static_cast<unsigned char>(t[i]))) {
                isNumber = false;
            }
        }

        if (isNumber) {
            return new NumberNode(stod(t));
        }

        return new VariableNode(t);
    }

    return nullptr;
}

//=====================================
// Parse whole program (Brace-Aware!)
//=====================================
ProgramNode* ASTParser::parseProgram(vector<string>& tokens) {
    ProgramNode* p = new ProgramNode();
    vector<string> current;
    int brace_depth = 0;
    int paren_depth = 0;

    for (size_t i = 0; i < tokens.size(); i++) {
        const string& t = tokens[i];

        if (t == "(") paren_depth++;
        else if (t == ")") { if (paren_depth > 0) paren_depth--; }
        else if (t == "{") brace_depth++;
        else if (t == "}") {
            if (brace_depth > 0) brace_depth--;
            current.push_back(t);

            // End of a top-level { ... } block
            if (brace_depth == 0) {
                StatementNode* s = parseStatement(current);
                if (s != nullptr) p->statements.push_back(s);
                current.clear();
            }
            continue;
        }

        // Top-level semicolon (outside of { ... } and for(...) headers)
        if (t == ";" && brace_depth == 0 && paren_depth == 0) {
            // Check if we are inside a `for:` header before its `{`
            if (!current.empty() && current[0] == "for:") {
                current.push_back(t);
                continue;
            }

            StatementNode* s = parseStatement(current);
            if (s != nullptr) p->statements.push_back(s);
            current.clear();
            continue;
        }

        current.push_back(t);
    }

    if (!current.empty()) {
        StatementNode* s = parseStatement(current);
        if (s != nullptr) p->statements.push_back(s);
    }

    return p;
}

//=====================================
// Parse { ... } block (Brace-Aware!)
//=====================================
BlockNode* ASTParser::parseBlock(vector<string>& tokens) {
    BlockNode* b = new BlockNode();
    vector<string> current;
    int depth = 0;
    int paren_depth = 0;

    for (auto& t : tokens) {
        if (t == "(") paren_depth++;
        else if (t == ")") { if (paren_depth > 0) paren_depth--; }

        if (t == "{") {
            depth++;
            if (depth == 1) continue; // Skip outer '{'
        }

        if (t == "}") {
            depth--;
            if (depth == 0) continue; // Skip outer '}'

            // A nested block inside this block just closed
            if (depth == 1) {
                current.push_back(t);
                StatementNode* s = parseStatement(current);
                if (s) b->statements.push_back(s);
                current.clear();
                continue;
            }
        }

        if (t == ";" && depth == 1 && paren_depth == 0) {
            if (!current.empty() && current[0] == "for:") {
                current.push_back(t);
                continue;
            }

            StatementNode* s = parseStatement(current);
            if (s) b->statements.push_back(s);
            current.clear();
            continue;
        }

        current.push_back(t);
    }

    if (!current.empty()) {
        StatementNode* s = parseStatement(current);
        if (s) b->statements.push_back(s);
    }

    return b;
}

//=====================================
// Parse one statement
//=====================================
StatementNode* ASTParser::parseStatement(vector<string>& t) {
    if (t.empty()) return nullptr;

    //---------------------------------
    // let: x = 100  OR  let: int x = 100  OR  let: x
    //---------------------------------
    if (t[0] == "let:") {
        string name = "";
        ASTNode* value = nullptr;

        int eq = -1;
        for (int i = 1; i < (int)t.size(); i++) {
            if (t[i] == "=") {
                eq = i;
                break;
            }
        }

        if (eq != -1) {
            // Variable name is always right before '='
            name = t[eq - 1];
            value = parse(t, eq + 1, (int)t.size() - 1);
        } else if (t.size() >= 2) {
            // Uninitialized variable (let: x  or  let: int x)
            name = t.back();
        }

        return new DeclareNode(name, value);
    }

    //---------------------------------
    // using: math
    //---------------------------------
    if (t[0] == "using:" && t.size() > 1) {
        return new UsingNode(t[1]);
    }

    //---------------------------------
    // break / continue
    //---------------------------------
    if (t[0] == "break") return new BreakNode();
    if (t[0] == "continue") return new ContinueNode();

    //---------------------------------
    // op: x + 5
    //---------------------------------
    if (t[0] == "op:") {
        ASTNode* expr = parse(t, 1, (int)t.size() - 1);
        return new OutputNode(expr);
    }

    //---------------------------------
    // ip: x
    //---------------------------------
    if (t[0] == "ip:" && t.size() > 1) {
        return new InputNode(t[1]);
    }

    //---------------------------------
    // return x
    //---------------------------------
    if (t[0] == "return") {
        ASTNode* expr = parse(t, 1, (int)t.size() - 1);
        return new ReturnNode(expr);
    }

  //---------------------------------
    // AGADO PRO FOR LOOP:
    // Format: for: start;step(cond){ ... }
    // Example: for: 100;-1(a<=r){}  OR  for: 0;1(i<10){}
    //---------------------------------
    if (t[0] == "for:" || t[0] == "for") {
        ForNode* node = new ForNode();

        // Allow both "for:" and "for :" (with a space)
        int h_start = 1;
        if (h_start < (int)t.size() && t[h_start] == ":") h_start++;

        int semi = -1, paren_open = -1, paren_close = -1, brace = -1;

        for (int i = h_start; i < (int)t.size(); i++) {
            if (t[i] == "{") { brace = i; break; }
            if (t[i] == ";" && semi == -1) semi = i;
        }
        if (semi == -1 || brace == -1) return nullptr;

        // Find the (condition) right before '{'
        paren_close = brace - 1;
        if (paren_close <= semi || t[paren_close] != ")") {
            cout << "Syntax Error in for: expected (...) before {\n";
            return nullptr;
        }

        int p_depth = 0;
        for (int i = paren_close; i > semi; i--) {
            if (t[i] == ")") p_depth++;
            else if (t[i] == "(") {
                p_depth--;
                if (p_depth == 0) {
                    paren_open = i;
                    break;
                }
            }
        }
        if (paren_open == -1) return nullptr;

        // 1. Slice tokens: start, step, condition, and body
        vector<string> startTokens(t.begin() + h_start, t.begin() + semi);
        vector<string> stepTokens(t.begin() + semi + 1, t.begin() + paren_open);
        vector<string> condTokens(t.begin() + paren_open + 1, t.begin() + paren_close);
        vector<string> blockTokens(t.begin() + brace, t.end());

        if (stepTokens.empty()) stepTokens = {"1"};

        // 2. Find the comparison operator inside (a <= r)
        int op_idx = -1;
        for (int i = 0; i < (int)condTokens.size(); i++) {
            const string& s = condTokens[i];
            if (s == "<=" || s == ">=" || s == "<" || s == ">" || s == "!=" || s == "==") {
                op_idx = i;
                break;
            }
        }
        if (op_idx <= 0 || op_idx >= (int)condTokens.size() - 1) {
            cout << "Syntax Error in for: invalid condition inside (...)\n";
            return nullptr;
        }

        vector<string> lhs(condTokens.begin(), condTokens.begin() + op_idx);
        string cmp_op = condTokens[op_idx];
        vector<string> rhs(condTokens.begin() + op_idx + 1, condTokens.end());

        auto is_ident = [](const vector<string>& side) {
            if (side.size() != 1) return false;
            const string& s = side[0];
            if (s.empty() || (!isalpha((unsigned char)s[0]) && s[0] != '_')) return false;
            return (s != "true" && s != "false");
        };

        bool lhs_id = is_ident(lhs);
        bool rhs_id = is_ident(rhs);
        bool is_neg_step = (!stepTokens.empty() && (stepTokens[0] == "-" || stepTokens[0][0] == '-'));

        // 3. Determine which side of (a <= r) is the loop variable
        string varName = "";
        if (lhs_id && !rhs_id) {
            varName = lhs[0]; // e.g. (i < 10) or (i <= n - 1)
        } else if (!lhs_id && rhs_id) {
            varName = rhs[0]; // e.g. (10 <= r) or (n - 1 <= r)
        } else if (lhs_id && rhs_id) {
            // Both are variables: use Step-Direction + Inequality logic
            if (cmp_op == "<" || cmp_op == "<=") {
                varName = is_neg_step ? rhs[0] : lhs[0]; // 100;-1(a<=r) -> r | 0;1(i<=n) -> i
            } else if (cmp_op == ">" || cmp_op == ">=") {
                varName = is_neg_step ? lhs[0] : rhs[0]; // 100;-1(r>=a) -> r | 0;1(n>=i) -> i
            } else {
                varName = rhs[0];
            }
        } else {
            cout << "Syntax Error in for: no loop variable found in (...)\n";
            return nullptr;
        }

        // 4. Build AST Nodes (Init, Condition, Step, Body)
        ASTNode* startAST = parse(startTokens, 0, (int)startTokens.size() - 1);
        node->init = new DeclareNode(varName, startAST);

        node->cond = parse(condTokens, 0, (int)condTokens.size() - 1);

        ASTNode* stepAST = parse(stepTokens, 0, (int)stepTokens.size() - 1);
        node->step = new AssignNode(varName, new BinaryNode("+", new VariableNode(varName), stepAST));

        node->body = parseBlock(blockTokens);
        return node;
    }

    //---------------------------------
    // while: condition { ... }
    //---------------------------------
    if (t[0] == "while:") {
        WhileNode* node = new WhileNode();
        int brace = -1;
        for (int i = 0; i < (int)t.size(); i++) {
            if (t[i] == "{") { brace = i; break; }
        }
        if (brace == -1) return nullptr;

        node->condition = parse(t, 1, brace - 1);
        vector<string> blockTokens(t.begin() + brace, t.end());
        node->body = parseBlock(blockTokens);
        return node;
    }

    //---------------------------------
    // if(condition){...}
    //---------------------------------
    if (t[0] == "if") {
        IfNode* node = new IfNode();
        int start = -1, end = -1;
        for (int i = 0; i < (int)t.size(); i++) {
            if (t[i] == "{") break;
            if (t[i] == "(" && start == -1) start = i;
            if (t[i] == ")") end = i;
        }
        if (start == -1 || end == -1) return nullptr;

        node->condition = parse(t, start + 1, end - 1);
        vector<string> bodyTokens(t.begin() + end + 1, t.end());
        node->body = parseBlock(bodyTokens);
        node->elseBody = nullptr;
        return node;
    }

    //---------------------------------
    // while(condition){...}
    //---------------------------------
    if (t[0] == "while") {
        WhileNode* node = new WhileNode();
        int start = -1, end = -1;
        for (int i = 0; i < (int)t.size(); i++) {
            if (t[i] == "{") break;
            if (t[i] == "(" && start == -1) start = i;
            if (t[i] == ")") end = i;
        }
        if (start == -1 || end == -1) return nullptr;

        node->condition = parse(t, start + 1, end - 1);
        vector<string> bodyTokens(t.begin() + end + 1, t.end());
        node->body = parseBlock(bodyTokens);
        return node;
    }

    //---------------------------------
    // UNIVERSAL AGADO FUNCTION:
    // func: name = [](a, &b) { ... }
    // func: name = [&](a, &b) { ... }
    //---------------------------------
    if (t[0] == "func:" || t[0] == "func") {
        // Must follow: func: name = [](){}
        if (t.size() < 5 || t[2] != "=") {
            cout << "Syntax Error: function must use 'func: name = [](){}'\n";
            return nullptr;
        }

        FunctionNode* f = new FunctionNode();
        f->name = t[1];

        int p_open = -1, p_close = -1, brace = -1;
        for (int i = 3; i < (int)t.size(); i++) {
            if (t[i] == "(" && p_open == -1) p_open = i;
            if (t[i] == ")" && brace == -1) p_close = i;
            if (t[i] == "{") { brace = i; break; }
        }
        if (p_open == -1 || p_close == -1 || brace == -1) return nullptr;

        // 1. Parse capture mode between '=' (index 2) and '(' (p_open)
        f->capture_global = false;
        for (int i = 3; i < p_open; i++) {
            if (t[i].find("&") != string::npos) {
                f->capture_global = true; // [&] -> allow globals
            }
        }

        // 2. Parse parameters inside (a, &b)
        bool next_is_ref = false;
        for (int i = p_open + 1; i < p_close; i++) {
            if (t[i] == ",") continue;
            if (t[i] == "&") {
                next_is_ref = true;
                continue;
            }

            string param = t[i];
            bool is_ref = next_is_ref;
            next_is_ref = false;

            if (!param.empty() && param[0] == '&') {
                is_ref = true;
                param = param.substr(1);
            }

            f->params.push_back(param);
            f->is_ref_param.push_back(is_ref);
        }

        // 3. Parse function body
        vector<string> body(t.begin() + brace, t.end());
        f->body = parseBlock(body);
        return f;
    }

    //---------------------------------
    // Standalone Function Call: name(a, b);
    //---------------------------------
    if (t.size() >= 3 && t[1] == "(" && t.back() == ")") {
        ASTNode* call = parse(t, 0, (int)t.size() - 1);
        return dynamic_cast<StatementNode*>(call);
    }
    //---------------------------------
    // Assignment: x = x + 1
    //---------------------------------
    if (t.size() > 2 && t[1] == "=") {
        string name = t[0];
        ASTNode* expr = parse(t, 2, (int)t.size() - 1);
        return new AssignNode(name, expr);
    }

    return nullptr;
}