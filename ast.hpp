#pragma once
#include <string>
#include <vector>

using namespace std;

//====================
// AST NODES
//====================
enum class NodeType {
    Program, Block, Declare, Assign, Output, Input, 
    Binary, Unary, Number, String, Bool, Variable, 
    If, While, For, Function, Call, Return, Break, Continue, Using
};

struct ASTNode {
    NodeType type;
    ASTNode(NodeType t) : type(t) {}
    virtual ~ASTNode() = default;
    virtual string getType() const = 0;
};

struct StatementNode : ASTNode {
    StatementNode(NodeType t) : ASTNode(t) {}
};

// --- Literals ---
struct NumberNode : ASTNode {
    double value;
    NumberNode(double v) : ASTNode(NodeType::Number), value(v) {}
    string getType() const override { return "Number"; }
};

struct StringNode : ASTNode {
    string value;
    StringNode(string v) : ASTNode(NodeType::String), value(v) {}
    string getType() const override { return "String"; }
};

struct BoolNode : ASTNode {
    bool value;
    BoolNode(bool v) : ASTNode(NodeType::Bool), value(v) {}
    string getType() const override { return "Bool"; }
};

// --- Variables & Operators ---
struct VariableNode : ASTNode {
    string name;
    VariableNode(string n) : ASTNode(NodeType::Variable), name(n) {}
    string getType() const override { return "Variable"; }
};

struct BinaryNode : ASTNode {
    string op;
    ASTNode* left;
    ASTNode* right;
    BinaryNode(string o, ASTNode* l, ASTNode* r)
        : ASTNode(NodeType::Binary), op(o), left(l), right(r) {}
    string getType() const override { return "Binary"; }
};

struct UnaryNode : ASTNode {
    string op;
    ASTNode* child;
    UnaryNode(string o, ASTNode* c)
        : ASTNode(NodeType::Unary), op(o), child(c) {}
    string getType() const override { return "Unary"; }
};

struct CallNode : StatementNode {
    string name;
    vector<ASTNode*> args;

    CallNode(string n, vector<ASTNode*> a)
        : StatementNode(NodeType::Call), name(n), args(a) {}
    string getType() const override { return "CallNode"; }
};

// --- Statements ---
struct AssignNode : StatementNode {
    string name;
    ASTNode* value;
    AssignNode(string n, ASTNode* v)
        : StatementNode(NodeType::Assign), name(n), value(v) {}
    string getType() const override { return "Assign"; }
};

struct DeclareNode : StatementNode {
    string name;
    ASTNode* value; // Can be nullptr if uninitialized
    DeclareNode(string n, ASTNode* v)
        : StatementNode(NodeType::Declare), name(n), value(v) {}
    string getType() const override { return "Declare"; }
};

struct OutputNode : StatementNode {
    ASTNode* expr;
    OutputNode(ASTNode* e)
        : StatementNode(NodeType::Output), expr(e) {}
    string getType() const override { return "Output"; }
};

struct InputNode : StatementNode {
    string name;
    InputNode(string n)
        : StatementNode(NodeType::Input), name(n) {}
    string getType() const override { return "Input"; }
};

struct ReturnNode : StatementNode {
    ASTNode* expr;
    ReturnNode(ASTNode* e)
        : StatementNode(NodeType::Return), expr(e) {}
    string getType() const override { return "Return"; }
};

struct BreakNode : StatementNode {
    BreakNode() : StatementNode(NodeType::Break) {}
    string getType() const override { return "Break"; }
};

struct ContinueNode : StatementNode {
    ContinueNode() : StatementNode(NodeType::Continue) {}
    string getType() const override { return "Continue"; }
};

struct UsingNode : StatementNode {
    string libName;
    UsingNode(string n)
        : StatementNode(NodeType::Using), libName(n) {}
    string getType() const override { return "Using"; }
};

// --- Control Flow ---
struct BlockNode : StatementNode {
    vector<StatementNode*> statements;
    BlockNode() : StatementNode(NodeType::Block) {}
    string getType() const override { return "Block"; }
};

struct IfNode : StatementNode {
    ASTNode* condition;
    BlockNode* body;
    BlockNode* elseBody; // nullptr if no else
    IfNode()
        : StatementNode(NodeType::If), condition(nullptr), body(nullptr), elseBody(nullptr) {}
    string getType() const override { return "If"; }
};

struct WhileNode : StatementNode {
    ASTNode* condition;
    BlockNode* body;
    WhileNode()
        : StatementNode(NodeType::While), condition(nullptr), body(nullptr) {}
    string getType() const override { return "While"; }
};

struct ForNode : StatementNode {
    StatementNode* init;
    ASTNode* cond;
    StatementNode* step;
    BlockNode* body;
    ForNode()
        : StatementNode(NodeType::For), init(nullptr), cond(nullptr), step(nullptr), body(nullptr) {}
    string getType() const override { return "For"; }
};

struct FunctionNode : StatementNode {
    string name;
    vector<string> params;
    vector<bool> is_ref_param;   // true if parameter is &b
    bool capture_global = false; // false = [], true = [&]
    BlockNode* body;

    FunctionNode()
        : StatementNode(NodeType::Function), body(nullptr) {}
    string getType() const override { return "FunctionNode"; }
};

struct ProgramNode : ASTNode {
    vector<StatementNode*> statements;
    ProgramNode() : ASTNode(NodeType::Program) {}
    string getType() const override { return "Program"; }
};

//====================
// PARSER
//====================
class ASTParser {
public:
    ASTNode* parse(vector<string>& tokens, int l, int r);
    ProgramNode* parseProgram(vector<string>& tokens);
    StatementNode* parseStatement(vector<string>& tokens);
    BlockNode* parseBlock(vector<string>& tokens);

private:
    ASTNode* build(vector<string>& tokens, int l, int r);
    int precedence(const string& op);
    bool isOperator(const string& s);
};