#include "ast.hpp"
#include <iostream>
#include <cctype>

using namespace std;

void tokenizeLine(const string& line, vector<string>& out) {
    string temp = "";

    for (size_t i = 0; i < line.size(); i++) {
        char c = line[i];

        // Skip // line comments
        if (c == '/' && i + 1 < line.size() && line[i + 1] == '/') {
            break;
        }

        // Whitespace (space, tab, Windows CR)
        if (c == ' ' || c == '\t' || c == '\r') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }
            continue;
        }

        // String literal (with escape support)
        if (c == '"') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }

            string str = "";
            i++;

            while (i < line.size()) {
                if (line[i] == '\\' && i + 1 < line.size()) {
                    if (line[i + 1] == 'n') str += '\n';
                    else if (line[i + 1] == 't') str += '\t';
                    else if (line[i + 1] == '"') str += '"';
                    else str += line[i + 1];
                    i += 2;
                    continue;
                }

                if (line[i] == '"') break;

                str += line[i];
                i++;
            }

            out.push_back("\"" + str + "\"");
            continue;
        }

        // Dot (supports 3.14 decimals, x.method(), and mod.func() calls)
        if (c == '.') {
            temp += c;
            continue;
        }

        if (c == '-' && (i == 0 || line[i - 1] == '(' || line[i - 1] == '=')) {
            temp += c;
            continue;
        }

        if (c == '\'') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }

            string ch = "";
            ch += c;
            i++;

            while (i < line.size()) {
                ch += line[i];
                if (line[i] == '\'') break;
                i++;
            }

            out.push_back(ch);
            continue;
        }

        // Operators (+ - * / ** ( ))
        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '(' || c == ')') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }

            if (c == '*' && i + 1 < line.size() && line[i + 1] == '*') {
                out.push_back("**");
                i++;
            } else {
                out.push_back(string(1, c));
            }
            continue;
        }

        if (c == '&' && i + 1 < line.size() && line[i + 1] == '&') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }
            out.push_back("&&");
            i++;
            continue;
        }

        if (c == '|' && i + 1 < line.size() && line[i + 1] == '|') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }
            out.push_back("||");
            i++;
            continue;
        }

        // Comparison operators
        if (c == '>' || c == '<' || c == '=' || c == '!') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }

            string op(1, c);
            if (i + 1 < line.size() && line[i + 1] == '=') {
                op += '=';
                i++;
            }

            out.push_back(op);
            continue;
        }

        // Punctuation & brackets
        if (c == ';' || c == '{' || c == '}' || c == ',' || c == '[' || c == ']') {
            if (!temp.empty()) {
                out.push_back(temp);
                temp = "";
            }
            out.push_back(string(1, c));
            continue;
        }

        if (c == ':' && i + 1 < line.size() && line[i + 1] == ':') {
            temp += "::";
            i++;
            continue;
        }

        temp += c;
    }

    if (!temp.empty()) out.push_back(temp);
}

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

static bool matchingBrackets(const vector<string>& tokens, int open_idx, int r) {
    if (open_idx >= r || tokens[open_idx] != "[" || tokens[r] != "]") return false;
    int depth = 0;
    for (int i = open_idx; i <= r; i++) {
        if (tokens[i] == "[") depth++;
        else if (tokens[i] == "]") {
            depth--;
            if (depth == 0) return (i == r);
        }
    }
    return false;
}

ASTNode* ASTParser::build(vector<string>& tokens, int l, int r) {
    if (l > r) return nullptr;

    while (matchingParens(tokens, l, r)) {
        l++;
        r--;
    }
    if (l > r) return nullptr;

    int depth = 0;
    int b_depth = 0;
    int best = -1;

    for (int i = r; i >= l; i--) {
        if (tokens[i] == ")") { depth++; continue; }
        if (tokens[i] == "(") { depth--; continue; }
        if (tokens[i] == "]") { b_depth++; continue; }
        if (tokens[i] == "[") { b_depth--; continue; }
        if (depth != 0 || b_depth != 0) continue;

        if (isOperator(tokens[i])) {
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

    if (l < r && (tokens[l] == "-" || tokens[l] == "!")) {
        ASTNode* child = build(tokens, l + 1, r);
        return new UnaryNode(tokens[l], child);
    }

    // 1. List Literal: [1, 2, 3, 4, 5] or []
    if (tokens[l] == "[" && matchingBrackets(tokens, l, r)) {
        vector<ASTNode*> elems;
        int i = l + 1;
        int start = i;
        int p_depth = 0, br_depth = 0;

        for (; i <= r; i++) {
            if (i < r) {
                if (tokens[i] == "(") p_depth++;
                else if (tokens[i] == ")") p_depth--;
                else if (tokens[i] == "[") br_depth++;
                else if (tokens[i] == "]") br_depth--;
            }
            if ((tokens[i] == "," && p_depth == 0 && br_depth == 0) || i == r) {
                if (start <= i - 1) {
                    elems.push_back(build(tokens, start, i - 1));
                }
                start = i + 1;
            }
        }
        return new ListLiteralNode(elems);
    }

    // 2. List / Map Element Access: x[i] or mp["key"] or mod.arr[i]
    if (l < r && matchingBrackets(tokens, l + 1, r)) {
        ASTNode* idx_expr = build(tokens, l + 2, r - 1);
        return new ListIndexNode(tokens[l], idx_expr);
    }

    // 3. Function, Library, Module, or Container Method Call
    if (l < r && matchingParens(tokens, l + 1, r)) {
        vector<ASTNode*> args;
        CallNode* node = new CallNode(tokens[l], args);

        int i = l + 2;
        int start = i;
        int p_depth = 0, br_depth = 0;

        for (; i <= r; i++) {
            if (i < r) {
                if (tokens[i] == "(") p_depth++;
                else if (tokens[i] == ")") p_depth--;
                else if (tokens[i] == "[") br_depth++;
                else if (tokens[i] == "]") br_depth--;
            }

            if ((tokens[i] == "," && p_depth == 0 && br_depth == 0) || i == r) {
                if (start <= i - 1) {
                    args.push_back(build(tokens, start, i - 1));
                }
                start = i + 1;
            }
        }

        node->args = args;
        return node;
    }

    // 4. Single token (Literals & Variables)
    if (l == r) {
        string t = tokens[l];

        if (t == "struct") return new ObjectNewNode();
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
            return new NumberNode(stod(t), dot);
        }

        return new VariableNode(t);
    }

    return nullptr;
}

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

            if (brace_depth == 0) {
                StatementNode* s = parseStatement(current);
                if (s != nullptr) p->statements.push_back(s);
                current.clear();
            }
            continue;
        }

        if (t == ";" && brace_depth == 0 && paren_depth == 0) {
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
            if (depth == 1) continue;
        }

        if (t == "}") {
            depth--;
            if (depth == 0) continue;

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

StatementNode* ASTParser::parseStatement(vector<string>& t) {
    if (t.empty()) return nullptr;

    // let: x = 100  OR  let: string s  OR  let: st = inrgngf.stack()
    if (t[0] == "let:") {
        string name = "";
        string explicit_type = "";
        ASTNode* value = nullptr;

        int eq = -1;
        for (int i = 1; i < (int)t.size(); i++) {
            if (t[i] == "=") {
                eq = i;
                break;
            }
        }

        if (eq != -1) {
            name = t[eq - 1];
            if (eq == 3) explicit_type = t[1];
            value = parse(t, eq + 1, (int)t.size() - 1);
        } else if (t.size() >= 2) {
            name = t.back();
            if (t.size() >= 3) explicit_type = t[1];
        }

        if (!value) {
            if (explicit_type == "string") value = new StringNode("");
            else if (explicit_type == "double" || explicit_type == "float") value = new NumberNode(0.0, true);
            else if (explicit_type == "bool") value = new BoolNode(false);
        }

        return new DeclareNode(name, value);
    }

    // list: x = [1, 2, 3, 4, 5];  OR  list: x;
    if (t[0] == "list:") {
        string name = "";
        ASTNode* value = nullptr;

        int eq = -1;
        for (int i = 1; i < (int)t.size(); i++) {
            if (t[i] == "=") { eq = i; break; }
        }

        if (eq != -1) {
            name = t[eq - 1];
            value = parse(t, eq + 1, (int)t.size() - 1);
        } else if (t.size() >= 2) {
            name = t.back();
        }

        if (!value) value = new ListLiteralNode({});
        return new DeclareNode(name, value);
    }

    // using: algorithum  OR  using: algorithum as  OR  using: algorithum as inrgngf
    if (t[0] == "using:" && t.size() > 1) {
        string lib = t[1];
        string alias = "";
        if (t.size() >= 4 && t[2] == "as") {
            alias = t[3];
        }
        return new UsingNode(lib, alias);
    }

    // import: "math_kit";  OR  import: "engine/physics" as phys;
    if (t[0] == "import:" && t.size() > 1) {
        string raw_path = t[1];
        if (raw_path.size() >= 2 && raw_path.front() == '"' && raw_path.back() == '"') {
            raw_path = raw_path.substr(1, raw_path.size() - 2);
        }

        string alias = "";
        if (t.size() >= 4 && t[2] == "as") {
            alias = t[3];
        } else {
            size_t slash = raw_path.find_last_of("/\\");
            alias = (slash == string::npos) ? raw_path : raw_path.substr(slash + 1);
            if (alias.size() > 4 && alias.substr(alias.size() - 4) == ".agd") {
                alias = alias.substr(0, alias.size() - 4);
            }
        }
        return new ImportNode(raw_path, alias);
    }

    if (t[0] == "break") return new BreakNode();
    if (t[0] == "continue") return new ContinueNode();

    // Multi-Output op: x, l, inrgngf.max(1, 2), mp["key"];
    if (t[0] == "op:") {
        vector<ASTNode*> exprs;
        int start = 1;
        int p_depth = 0;
        int b_depth = 0;

        for (int i = 1; i <= (int)t.size(); i++) {
            if (i < (int)t.size()) {
                if (t[i] == "(") p_depth++;
                else if (t[i] == ")") p_depth--;
                else if (t[i] == "[") b_depth++;
                else if (t[i] == "]") b_depth--;
            }
            if (i == (int)t.size() || (t[i] == "," && p_depth == 0 && b_depth == 0)) {
                if (start <= i - 1) {
                    ASTNode* e = parse(t, start, i - 1);
                    if (e) exprs.push_back(e);
                }
                start = i + 1;
            }
        }
        return new OutputNode(exprs);
    }

    // Multi-Input ip: x;  OR  ip: x, y, z;
    if (t[0] == "ip:" && t.size() > 1) {
        vector<string> names;
        for (size_t i = 1; i < t.size(); i++) {
            if (t[i] != ",") names.push_back(t[i]);
        }
        return new InputNode(names);
    }

    if (t[0] == "return") {
        ASTNode* expr = parse(t, 1, (int)t.size() - 1);
        return new ReturnNode(expr);
    }

    if (t[0] == "for:" || t[0] == "for") {
        ForNode* node = new ForNode();

        int h_start = 1;
        if (h_start < (int)t.size() && t[h_start] == ":") h_start++;

        int semi = -1, paren_open = -1, paren_close = -1, brace = -1;

        for (int i = h_start; i < (int)t.size(); i++) {
            if (t[i] == "{") { brace = i; break; }
            if (t[i] == ";" && semi == -1) semi = i;
        }
        if (semi == -1 || brace == -1) return nullptr;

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

        vector<string> startTokens(t.begin() + h_start, t.begin() + semi);
        vector<string> stepTokens(t.begin() + semi + 1, t.begin() + paren_open);
        vector<string> condTokens(t.begin() + paren_open + 1, t.begin() + paren_close);
        vector<string> blockTokens(t.begin() + brace, t.end());

        if (stepTokens.empty()) stepTokens = {"1"};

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

        string varName = "";
        if (lhs_id && !rhs_id) {
            varName = lhs[0];
        } else if (!lhs_id && rhs_id) {
            varName = rhs[0];
        } else if (lhs_id && rhs_id) {
            if (cmp_op == "<" || cmp_op == "<=") {
                varName = is_neg_step ? rhs[0] : lhs[0];
            } else if (cmp_op == ">" || cmp_op == ">=") {
                varName = is_neg_step ? lhs[0] : rhs[0];
            } else {
                varName = rhs[0];
            }
        } else {
            cout << "Syntax Error in for: no loop variable found in (...)\n";
            return nullptr;
        }

        ASTNode* startAST = parse(startTokens, 0, (int)startTokens.size() - 1);
        node->init = new DeclareNode(varName, startAST);
        node->cond = parse(condTokens, 0, (int)condTokens.size() - 1);

        ASTNode* stepAST = parse(stepTokens, 0, (int)stepTokens.size() - 1);
        node->step = new AssignNode(varName, new BinaryNode("+", new VariableNode(varName), stepAST));
        node->body = parseBlock(blockTokens);
        return node;
    }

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

    if (t[0] == "func:" || t[0] == "func") {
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

        f->capture_global = false;
        for (int i = 3; i < p_open; i++) {
            if (t[i].find("&") != string::npos) {
                f->capture_global = true;
            }
        }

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

        vector<string> body(t.begin() + brace, t.end());
        f->body = parseBlock(body);
        return f;
    }

    // Standalone Function / Method Call: name(a, b); or mod.fn(a); or st.push(10);
    if (t.size() >= 3 && t[1] == "(" && t.back() == ")") {
        ASTNode* call = parse(t, 0, (int)t.size() - 1);
        return dynamic_cast<StatementNode*>(call);
    }

    // List / Map Element Assignment: x[i] = val; or mp["key"] = val; or mod.arr[i] = val;
    if (t.size() >= 5 && t[1] == "[") {
        int close_b = -1, b_depth = 0;
        for (int i = 1; i < (int)t.size(); i++) {
            if (t[i] == "[") b_depth++;
            else if (t[i] == "]") {
                b_depth--;
                if (b_depth == 0) { close_b = i; break; }
            }
        }
        if (close_b != -1 && close_b + 1 < (int)t.size() && t[close_b + 1] == "=") {
            ASTNode* idx_expr = parse(t, 2, close_b - 1);
            ASTNode* val_expr = parse(t, close_b + 2, (int)t.size() - 1);
            return new ListAssignNode(t[0], idx_expr, val_expr);
        }
    }

    // Assignment: x = x + 1
    if (t.size() > 2 && t[1] == "=") {
        string name = t[0];
        ASTNode* expr = parse(t, 2, (int)t.size() - 1);
        return new AssignNode(name, expr);
    }

    return nullptr;
}