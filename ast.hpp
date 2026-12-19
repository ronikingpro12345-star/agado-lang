#pragma once
#include <string>
#include <vector>

using namespace std;

enum class NodeType {
    Program, Block, Using, Import, Function, Return, Call,
    Declare, Assign, Output, Input, If, While, For,
    Break, Continue, Binary, Unary, Number, Bool, String, Variable,
    ListLiteral, ListIndex, ListAssign, ObjectNew
};

struct ASTNode {
    NodeType type;
    virtual ~ASTNode() = default;
    virtual string getType() const { return "ASTNode"; }
};

struct StatementNode : ASTNode {};

struct ProgramNode : ASTNode {
    vector<StatementNode*> statements;
    ProgramNode() { type = NodeType::Program; }
};

struct BlockNode : StatementNode {
    vector<StatementNode*> statements;
    BlockNode() { type = NodeType::Block; }
};

// Supports `using: algorithum`, `using: algorithum as;`, AND `using: algorithum as inrgngf`
struct UsingNode : StatementNode {
    string libName;
    string alias;
    UsingNode(string n, string a = "") : libName(n), alias(a) {
        type = NodeType::Using;
    }
};

// Supports `import: "physics";`, `import: "engine/vec";`, `import: "../dsu" as d;`
struct ImportNode : StatementNode {
    string path;
    string alias;
    ImportNode(string p, string a) : path(std::move(p)), alias(std::move(a)) {
        type = NodeType::Import;
    }
};

struct NumberNode : ASTNode {
    double value;
    bool is_float;
    NumberNode(double v, bool flt = false) : value(v), is_float(flt) {
        type = NodeType::Number;
    }
};

struct BoolNode : ASTNode {
    bool value;
    BoolNode(bool v) : value(v) { type = NodeType::Bool; }
};

struct StringNode : ASTNode {
    string value;
    StringNode(string v) : value(v) { type = NodeType::String; }
};

struct VariableNode : ASTNode {
    string name;
    VariableNode(string n) : name(n) { type = NodeType::Variable; }
};

struct UnaryNode : ASTNode {
    string op;
    ASTNode* child;
    UnaryNode(string o, ASTNode* c) : op(o), child(c) { type = NodeType::Unary; }
};

struct BinaryNode : ASTNode {
    string op;
    ASTNode* left;
    ASTNode* right;
    BinaryNode(string o, ASTNode* l, ASTNode* r) : op(o), left(l), right(r) {
        type = NodeType::Binary;
    }
};

struct CallNode : StatementNode {
    string name;
    vector<ASTNode*> args;
    CallNode(string n, const vector<ASTNode*>& a) : name(n), args(a) {
        type = NodeType::Call;
    }
};

struct DeclareNode : StatementNode {
    string name;
    ASTNode* value;
    DeclareNode(string n, ASTNode* v) : name(n), value(v) {
        type = NodeType::Declare;
    }
};

struct AssignNode : StatementNode {
    string name;
    ASTNode* value;
    AssignNode(string n, ASTNode* v) : name(n), value(v) {
        type = NodeType::Assign;
    }
};

struct OutputNode : StatementNode {
    vector<ASTNode*> exprs;
    OutputNode(const vector<ASTNode*>& e) : exprs(e) { type = NodeType::Output; }
    OutputNode(ASTNode* e) {
        type = NodeType::Output;
        if (e) exprs.push_back(e);
    }
};

struct InputNode : StatementNode {
    vector<string> names;
    InputNode(const string& n) {
        type = NodeType::Input;
        names.push_back(n);
    }
    InputNode(const vector<string>& n) : names(n) {
        type = NodeType::Input;
    }
};

struct ObjectNewNode : public ASTNode {
    ObjectNewNode() { type = NodeType::ObjectNew; }
};

struct ReturnNode : StatementNode {
    ASTNode* expr;
    ReturnNode(ASTNode* e) : expr(e) { type = NodeType::Return; }
};

struct BreakNode : StatementNode {
    BreakNode() { type = NodeType::Break; }
};

struct ContinueNode : StatementNode {
    ContinueNode() { type = NodeType::Continue; }
};

struct IfNode : StatementNode {
    ASTNode* condition = nullptr;
    BlockNode* body = nullptr;
    BlockNode* elseBody = nullptr;
    IfNode() { type = NodeType::If; }
};

struct WhileNode : StatementNode {
    ASTNode* condition = nullptr;
    BlockNode* body = nullptr;
    WhileNode() { type = NodeType::While; }
};

struct ForNode : StatementNode {
    StatementNode* init = nullptr;
    ASTNode* cond = nullptr;
    StatementNode* step = nullptr;
    BlockNode* body = nullptr;
    ForNode() { type = NodeType::For; }
};

struct FunctionNode : StatementNode {
    string name;
    vector<string> params;
    vector<bool> is_ref_param;
    bool capture_global = false;
    BlockNode* body = nullptr;
    FunctionNode() { type = NodeType::Function; }
};

struct ListLiteralNode : ASTNode {
    std::vector<ASTNode*> elements;
    ListLiteralNode(const std::vector<ASTNode*>& elems) : elements(elems) {
        type = NodeType::ListLiteral;
    }
};

struct ListIndexNode : ASTNode {
    std::string name;
    ASTNode* index;
    ListIndexNode(const std::string& n, ASTNode* idx) : name(n), index(idx) {
        type = NodeType::ListIndex;
    }
};

struct ListAssignNode : StatementNode {
    std::string name;
    ASTNode* index;
    ASTNode* value;
    ListAssignNode(const std::string& n, ASTNode* idx, ASTNode* val)
        : name(n), index(idx), value(val) {
        type = NodeType::ListAssign;
    }
};

// Shared line tokenizer used by main() and BytecodeCompiler
void tokenizeLine(const string& line, vector<string>& out);

class ASTParser {
public:
    bool isOperator(const string& s);
    int precedence(const string& op);
    ASTNode* parse(vector<string>& tokens, int l, int r);
    ASTNode* build(vector<string>& tokens, int l, int r);
    ProgramNode* parseProgram(vector<string>& tokens);
    BlockNode* parseBlock(vector<string>& tokens);
    StatementNode* parseStatement(vector<string>& t);
};