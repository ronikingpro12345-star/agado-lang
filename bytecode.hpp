#pragma once
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <cstdint>
#include "ast.hpp"

using namespace std;

//=====================================================
// 1. TAGGED VM VALUE (16 Bytes)
//=====================================================
enum class ValType : uint8_t { INT, DOUBLE, BOOL, STRING };

struct AgdVal {
    ValType type = ValType::INT;
    union {
        long long i;
        double d;
        bool b;
        int str_id;
    };

    AgdVal() : type(ValType::INT), i(0) {}

    static inline AgdVal fromInt(long long v) { AgdVal x; x.type = ValType::INT; x.i = v; return x; }
    static inline AgdVal fromDouble(double v) { AgdVal x; x.type = ValType::DOUBLE; x.d = v; return x; }
    static inline AgdVal fromBool(bool v)     { AgdVal x; x.type = ValType::BOOL; x.b = v; return x; }
    static inline AgdVal fromStr(int id)      { AgdVal x; x.type = ValType::STRING; x.str_id = id; return x; }

    inline double asNum() const {
        if (type == ValType::INT) return (double)i;
        if (type == ValType::DOUBLE) return d;
        if (type == ValType::BOOL) return b ? 1.0 : 0.0;
        return 0.0;
    }

    inline bool isTruthy() const {
        if (type == ValType::INT) return i != 0;
        if (type == ValType::BOOL) return b;
        if (type == ValType::DOUBLE) return d != 0.0;
        return true;
    }
};

//=====================================================
// 2. VM OPCODES (Including Fused Register Branches)
//=====================================================
enum class OpCode : uint8_t {
    CONST_INT = 0,
    CONST_DBL,
    CONST_BOOL,
    CONST_STR,

    LOAD_GLOBAL,
    STORE_GLOBAL,
    LOAD_LOCAL,
    STORE_LOCAL,

    // Fused Register Arithmetic
    ADD_GLOBAL_INT,
    ADD_GLOBAL_GLOBAL,
    ADD_LOCAL_INT,
    ADD_LOCAL_LOCAL,

    // Fused Register Conditional Jumps (Zero Stack Push/Pop!)
    JMP_NOT_LT_GI,      // if (!(globals[a].i < imm_i)) ip = b
    JMP_NOT_LTE_GI,     // if (!(globals[a].i <= imm_i)) ip = b
    JMP_NOT_LT_GG,      // if (!(globals[a].i < globals[c].i)) ip = b
    JMP_NOT_LTE_GG,     // if (!(globals[a].i <= globals[c].i)) ip = b

    // Lua-style 1-Instruction Loop Footer (Step + Compare + Branch)
    FOR_STEP_LT_GI,     // globals[a].i += c; if (globals[a].i < imm_i) ip = b
    FOR_STEP_LT_GG,     // globals[a].i += c; if (globals[a].i < globals[b].i) ip = imm_i

    // General Stack Math & Logic
    ADD, SUB, MUL, DIV, POW,
    EQ, NEQ, LT, GT, LTE, GTE, AND, OR,
    NEG, NOT,

    // General Jumps
    JMP,
    JMP_FALSE,

    // Functions & Native Math
    BIND_REF,
    CALL,
    RET,
    MATH_NATIVE,

    // I/O
    PRINT,
    INPUT_GLOBAL,
    INPUT_LOCAL,
    HALT
};

struct Instruction {
    OpCode op;
    int a = 0;
    int b = 0;
    int c = 0;
    long long imm_i = 0;
    double imm_d = 0.0;
};

struct FuncProto {
    string name;
    int entry_ip = 0;
    int param_count = 0;
    int local_count = 0;
    bool capture_global = false;
    vector<bool> is_ref_param;
};

//=====================================================
// 3. BYTECODE COMPILER (With Register Branch Fusion)
//=====================================================
class BytecodeCompiler {
    struct LoopCtx {
        vector<int> break_jumps;
        vector<int> continue_jumps;
    };

    unordered_map<string, int> global_slots;
    unordered_map<string, int> local_slots;
    unordered_map<string, int> func_ids;
    unordered_set<string> active_libs;

    bool in_function = false;
    bool current_fn_captures_global = false;
    vector<LoopCtx> loop_stack;

    int getOrCreateGlobal(const string& name) {
        auto it = global_slots.find(name);
        if (it != global_slots.end()) return it->second;
        int id = (int)global_slots.size();
        global_slots[name] = id;
        return id;
    }

    int getOrCreateLocal(const string& name) {
        auto it = local_slots.find(name);
        if (it != local_slots.end()) return it->second;
        int id = (int)local_slots.size();
        local_slots[name] = id;
        return id;
    }

    bool resolveVar(const string& name, int& slot_out, bool create_if_missing = false) {
        if (in_function) {
            auto it = local_slots.find(name);
            if (it != local_slots.end()) { slot_out = it->second; return true; }
            if (current_fn_captures_global) {
                auto git = global_slots.find(name);
                if (git != global_slots.end()) { slot_out = git->second; return false; }
            } else if (global_slots.count(name)) {
                cout << "VM Compile Error: Isolated function [] cannot access global '" << name << "'\n";
                has_error = true; slot_out = 0; return true;
            }
            if (create_if_missing) { slot_out = getOrCreateLocal(name); return true; }
            cout << "VM Compile Error: Undeclared local variable '" << name << "'\n";
            has_error = true; slot_out = 0; return true;
        } else {
            if (create_if_missing) { slot_out = getOrCreateGlobal(name); return false; }
            auto git = global_slots.find(name);
            if (git == global_slots.end()) {
                cout << "VM Compile Error: Undeclared variable '" << name << "'\n";
                has_error = true; slot_out = 0; return false;
            }
            slot_out = git->second;
            return false;
        }
    }

    int addString(const string& s) {
        str_pool.push_back(s);
        return (int)str_pool.size() - 1;
    }

    int emit(OpCode op, int a = 0, int b = 0, int c = 0, long long imm_i = 0) {
        code.push_back({op, a, b, c, imm_i, 0.0});
        return (int)code.size() - 1;
    }

    int emitInt(long long val) {
        code.push_back({OpCode::CONST_INT, 0, 0, 0, val, 0.0});
        return (int)code.size() - 1;
    }

    int emitDbl(double val) {
        code.push_back({OpCode::CONST_DBL, 0, 0, 0, 0, val});
        return (int)code.size() - 1;
    }

    int getMathNativeId(const string& fn) {
        if (fn == "add")   return 1;
        if (fn == "sub")   return 2;
        if (fn == "mul")   return 3;
        if (fn == "div")   return 4;
        if (fn == "sq")    return 5;
        if (fn == "sqrt")  return 6;
        if (fn == "abs")   return 7;
        if (fn == "round") return 8;
        if (fn == "ceil")  return 9;
        if (fn == "floor") return 10;
        return 0;
    }

    void compileCall(CallNode* call, bool keep_result) {
        size_t colon = call->name.find("::");
        if (colon != string::npos) {
            string lib = call->name.substr(0, colon);
            string fn  = call->name.substr(colon + 2);
            if (!active_libs.count(lib)) {
                cout << "VM Compile Error: Library not included: " << lib << "\n";
                has_error = true; return;
            }
            int math_id = getMathNativeId(fn);
            for (auto arg : call->args) compileExpr(arg);
            emit(OpCode::MATH_NATIVE, math_id, (int)call->args.size(), keep_result ? 1 : 0);
            return;
        }

        auto it = func_ids.find(call->name);
        if (it == func_ids.end()) {
            cout << "VM Compile Error: Function not found: " << call->name << "\n";
            has_error = true; return;
        }
        int fid = it->second;
        const FuncProto& proto = funcs[fid];

        for (auto arg : call->args) compileExpr(arg);

        for (size_t i = 0; i < call->args.size() && i < proto.is_ref_param.size(); i++) {
            if (proto.is_ref_param[i] && call->args[i]->type == NodeType::Variable) {
                string vname = static_cast<VariableNode*>(call->args[i])->name;
                int slot = 0;
                bool is_loc = resolveVar(vname, slot, false);
                emit(OpCode::BIND_REF, (int)i, slot, is_loc ? 1 : 0);
            }
        }
        emit(OpCode::CALL, fid, (int)call->args.size(), keep_result ? 1 : 0);
    }

    void compileExpr(ASTNode* node) {
        if (!node) { emitInt(0); return; }

        switch (node->type) {
            case NodeType::Number: {
                double v = static_cast<NumberNode*>(node)->value;
                if (v == floor(v) && abs(v) < 9e15) emitInt((long long)v);
                else emitDbl(v);
                break;
            }
            case NodeType::Bool:
                emit(OpCode::CONST_BOOL, static_cast<BoolNode*>(node)->value ? 1 : 0);
                break;
            case NodeType::String:
                emit(OpCode::CONST_STR, addString(static_cast<StringNode*>(node)->value));
                break;
            case NodeType::Variable: {
                int slot = 0;
                bool is_loc = resolveVar(static_cast<VariableNode*>(node)->name, slot, false);
                emit(is_loc ? OpCode::LOAD_LOCAL : OpCode::LOAD_GLOBAL, slot);
                break;
            }
            case NodeType::Unary: {
                auto u = static_cast<UnaryNode*>(node);
                compileExpr(u->child);
                if (u->op == "-") emit(OpCode::NEG);
                else if (u->op == "!") emit(OpCode::NOT);
                break;
            }
            case NodeType::Call:
                compileCall(static_cast<CallNode*>(node), true);
                break;
            case NodeType::Binary: {
                auto b = static_cast<BinaryNode*>(node);
                compileExpr(b->left);
                compileExpr(b->right);
                if (b->op == "+")       emit(OpCode::ADD);
                else if (b->op == "-")  emit(OpCode::SUB);
                else if (b->op == "*")  emit(OpCode::MUL);
                else if (b->op == "/")  emit(OpCode::DIV);
                else if (b->op == "**") emit(OpCode::POW);
                else if (b->op == "==") emit(OpCode::EQ);
                else if (b->op == "!=") emit(OpCode::NEQ);
                else if (b->op == "<")  emit(OpCode::LT);
                else if (b->op == ">")  emit(OpCode::GT);
                else if (b->op == "<=") emit(OpCode::LTE);
                else if (b->op == ">=") emit(OpCode::GTE);
                else if (b->op == "&&") emit(OpCode::AND);
                else if (b->op == "||") emit(OpCode::OR);
                break;
            }
            default: emitInt(0); break;
        }
    }

    // Fused Register Branch Compiler (Eliminates stack push/pop on conditions!)
    int compileCondJumpFalse(ASTNode* cond) {
        if (!in_function && cond && cond->type == NodeType::Binary) {
            auto bin = static_cast<BinaryNode*>(cond);
            if (bin->left && bin->left->type == NodeType::Variable) {
                int lslot = 0;
                resolveVar(static_cast<VariableNode*>(bin->left)->name, lslot, false);

                // Case 1: Global Var vs Integer Constant (e.g., i < 1000000)
                if (bin->right && bin->right->type == NodeType::Number) {
                    double rv = static_cast<NumberNode*>(bin->right)->value;
                    if (rv == floor(rv)) {
                        if (bin->op == "<")  return emit(OpCode::JMP_NOT_LT_GI,  lslot, 0, 0, (long long)rv);
                        if (bin->op == "<=") return emit(OpCode::JMP_NOT_LTE_GI, lslot, 0, 0, (long long)rv);
                    }
                }
                // Case 2: Global Var vs Global Var (e.g., i < limit  or  a <= r)
                if (bin->right && bin->right->type == NodeType::Variable) {
                    int rslot = 0;
                    resolveVar(static_cast<VariableNode*>(bin->right)->name, rslot, false);
                    if (bin->op == "<")  return emit(OpCode::JMP_NOT_LT_GG,  lslot, 0, rslot);
                    if (bin->op == "<=") return emit(OpCode::JMP_NOT_LTE_GG, lslot, 0, rslot);
                }
            }
        }
        compileExpr(cond);
        return emit(OpCode::JMP_FALSE);
    }

    void patchJumpTarget(int jmp_idx, int target_ip) {
        OpCode op = code[jmp_idx].op;
        if (op == OpCode::JMP_NOT_LT_GI || op == OpCode::JMP_NOT_LTE_GI ||
            op == OpCode::JMP_NOT_LT_GG || op == OpCode::JMP_NOT_LTE_GG) {
            code[jmp_idx].b = target_ip;
        } else {
            code[jmp_idx].a = target_ip;
        }
    }

    bool tryEmitFusedAssign(int dst_slot, bool dst_local, const string& dst_name, ASTNode* rhs) {
        if (!rhs || rhs->type != NodeType::Binary) return false;
        auto bin = static_cast<BinaryNode*>(rhs);
        if (bin->op != "+" && bin->op != "-") return false;
        if (!bin->left || bin->left->type != NodeType::Variable) return false;
        if (static_cast<VariableNode*>(bin->left)->name != dst_name) return false;

        long long sign = (bin->op == "+") ? 1 : -1;

        if (bin->right && bin->right->type == NodeType::Number) {
            double v = static_cast<NumberNode*>(bin->right)->value;
            if (v == floor(v)) {
                emit(dst_local ? OpCode::ADD_LOCAL_INT : OpCode::ADD_GLOBAL_INT,
                     dst_slot, 0, 0, sign * (long long)v);
                return true;
            }
        }
        if (bin->right && bin->right->type == NodeType::Unary) {
            auto u = static_cast<UnaryNode*>(bin->right);
            if (u->op == "-" && u->child && u->child->type == NodeType::Number) {
                double v = static_cast<NumberNode*>(u->child)->value;
                if (v == floor(v)) {
                    emit(dst_local ? OpCode::ADD_LOCAL_INT : OpCode::ADD_GLOBAL_INT,
                         dst_slot, 0, 0, -sign * (long long)v);
                    return true;
                }
            }
        }
        if (bin->op == "+" && bin->right && bin->right->type == NodeType::Variable) {
            string rname = static_cast<VariableNode*>(bin->right)->name;
            int rslot = 0;
            bool r_local = resolveVar(rname, rslot, false);
            if (dst_local == r_local) {
                emit(dst_local ? OpCode::ADD_LOCAL_LOCAL : OpCode::ADD_GLOBAL_GLOBAL, dst_slot, rslot);
                return true;
            }
        }
        return false;
    }

    void compileStmt(StatementNode* stmt) {
        if (!stmt || has_error) return;

        switch (stmt->type) {
            case NodeType::Using:
                active_libs.insert(static_cast<UsingNode*>(stmt)->libName);
                break;

            case NodeType::Block: {
                auto blk = static_cast<BlockNode*>(stmt);
                for (auto s : blk->statements) compileStmt(s);
                break;
            }

            case NodeType::Declare: {
                auto decl = static_cast<DeclareNode*>(stmt);
                compileExpr(decl->value);
                int slot = 0;
                bool is_loc = resolveVar(decl->name, slot, true);
                emit(is_loc ? OpCode::STORE_LOCAL : OpCode::STORE_GLOBAL, slot);
                break;
            }

            case NodeType::Assign: {
                auto asgn = static_cast<AssignNode*>(stmt);
                int slot = 0;
                bool is_loc = resolveVar(asgn->name, slot, false);
                if (has_error) return;
                if (tryEmitFusedAssign(slot, is_loc, asgn->name, asgn->value)) break;
                compileExpr(asgn->value);
                emit(is_loc ? OpCode::STORE_LOCAL : OpCode::STORE_GLOBAL, slot);
                break;
            }

            case NodeType::Output: {
                compileExpr(static_cast<OutputNode*>(stmt)->expr);
                emit(OpCode::PRINT);
                break;
            }

            case NodeType::Input: {
                auto in = static_cast<InputNode*>(stmt);
                int slot = 0;
                bool is_loc = resolveVar(in->name, slot, false);
                emit(is_loc ? OpCode::INPUT_LOCAL : OpCode::INPUT_GLOBAL, slot);
                break;
            }

            case NodeType::Call:
                compileCall(static_cast<CallNode*>(stmt), false);
                break;

            case NodeType::Return: {
                auto ret = static_cast<ReturnNode*>(stmt);
                if (ret->expr) { compileExpr(ret->expr); emit(OpCode::RET, 1); }
                else emit(OpCode::RET, 0);
                break;
            }

            case NodeType::Function: {
                auto fn = static_cast<FunctionNode*>(stmt);
                int fid = func_ids[fn->name];
                int jmp_over = emit(OpCode::JMP);

                funcs[fid].entry_ip = (int)code.size();
                in_function = true;
                current_fn_captures_global = fn->capture_global;
                local_slots.clear();

                for (const string& p : fn->params) getOrCreateLocal(p);
                compileStmt(fn->body);
                emit(OpCode::RET, 0);

                funcs[fid].local_count = (int)local_slots.size();
                in_function = false;
                current_fn_captures_global = false;
                code[jmp_over].a = (int)code.size();
                break;
            }

            case NodeType::If: {
                auto ifn = static_cast<IfNode*>(stmt);
                int jmp_false = compileCondJumpFalse(ifn->condition);
                compileStmt(ifn->body);

                if (ifn->elseBody) {
                    int jmp_end = emit(OpCode::JMP);
                    patchJumpTarget(jmp_false, (int)code.size());
                    compileStmt(ifn->elseBody);
                    code[jmp_end].a = (int)code.size();
                } else {
                    patchJumpTarget(jmp_false, (int)code.size());
                }
                break;
            }

            case NodeType::While: {
                auto wn = static_cast<WhileNode*>(stmt);
                int loop_start = (int)code.size();
                int exit_jmp = compileCondJumpFalse(wn->condition);

                loop_stack.push_back({});
                compileStmt(wn->body);
                LoopCtx ctx = loop_stack.back();
                loop_stack.pop_back();

                for (int c_idx : ctx.continue_jumps) code[c_idx].a = loop_start;
                emit(OpCode::JMP, loop_start);

                int loop_end = (int)code.size();
                patchJumpTarget(exit_jmp, loop_end);
                for (int b_idx : ctx.break_jumps) code[b_idx].a = loop_end;
                break;
            }

            case NodeType::For: {
                auto fn = static_cast<ForNode*>(stmt);
                compileStmt(fn->init);

                int loop_start = (int)code.size();
                int exit_jmp = compileCondJumpFalse(fn->cond);
                int body_start = (int)code.size();

                loop_stack.push_back({});
                compileStmt(fn->body);
                LoopCtx ctx = loop_stack.back();
                loop_stack.pop_back();

                int step_target = (int)code.size();
                for (int c_idx : ctx.continue_jumps) code[c_idx].a = step_target;

                compileStmt(fn->step);

                // 🔥 LUA-STYLE FORLOOP FUSION:
                // If step is ADD_GLOBAL_INT and header is JMP_NOT_LT_GI on the same variable,
                // fuse the step + comparison + branch into 1 instruction jumping straight to body_start!
                Instruction& last_inst = code.back();
                Instruction& cond_inst = code[exit_jmp];

                if (last_inst.op == OpCode::ADD_GLOBAL_INT &&
                    cond_inst.op == OpCode::JMP_NOT_LT_GI &&
                    last_inst.a == cond_inst.a) {
                    int var_slot = last_inst.a;
                    int step_val = (int)last_inst.imm_i;
                    long long limit_val = cond_inst.imm_i;
                    code.pop_back(); // replace ADD_GLOBAL_INT + JMP with FOR_STEP_LT_GI
                    emit(OpCode::FOR_STEP_LT_GI, var_slot, body_start, step_val, limit_val);
                }
                else if (last_inst.op == OpCode::ADD_GLOBAL_INT &&
                         cond_inst.op == OpCode::JMP_NOT_LT_GG &&
                         last_inst.a == cond_inst.a) {
                    int var_slot = last_inst.a;
                    int step_val = (int)last_inst.imm_i;
                    int lim_slot = cond_inst.c;
                    code.pop_back();
                    emit(OpCode::FOR_STEP_LT_GG, var_slot, lim_slot, step_val, body_start);
                }
                else {
                    emit(OpCode::JMP, loop_start);
                }

                int loop_end = (int)code.size();
                patchJumpTarget(exit_jmp, loop_end);
                for (int b_idx : ctx.break_jumps) code[b_idx].a = loop_end;
                break;
            }

            case NodeType::Break: {
                if (!loop_stack.empty()) {
                    int j = emit(OpCode::JMP);
                    loop_stack.back().break_jumps.push_back(j);
                }
                break;
            }

            case NodeType::Continue: {
                if (!loop_stack.empty()) {
                    int j = emit(OpCode::JMP);
                    loop_stack.back().continue_jumps.push_back(j);
                }
                break;
            }

            default: break;
        }
    }

public:
    vector<Instruction> code;
    vector<string> str_pool;
    vector<FuncProto> funcs;
    int num_globals = 0;
    bool has_error = false;

    bool compileProgram(ProgramNode* root) {
        code.clear(); str_pool.clear(); funcs.clear();
        global_slots.clear(); local_slots.clear();
        func_ids.clear(); active_libs.clear();
        has_error = false;

        if (!root) return false;

        for (auto stmt : root->statements) {
            if (stmt && stmt->type == NodeType::Function) {
                auto fn = static_cast<FunctionNode*>(stmt);
                int fid = (int)funcs.size();
                func_ids[fn->name] = fid;
                funcs.push_back({fn->name, 0, (int)fn->params.size(), 0, fn->capture_global, fn->is_ref_param});
            }
        }

        for (auto stmt : root->statements) {
            compileStmt(stmt);
            if (has_error) return false;
        }

        emit(OpCode::HALT);
        num_globals = (int)global_slots.size();
        return !has_error;
    }
};

//=====================================================
// 4. DIRECT-THREADED AGADO VM (GCC Computed Goto)
//=====================================================
class BytecodeVM {
    struct RefBinding { int param_idx; AgdVal* target_ptr; };
    struct CallFrame  { int return_ip; int caller_bp; int ref_start; int ref_count; bool keep_return; };

    static inline AgdVal mathOp(const AgdVal& L, const AgdVal& R, OpCode op, vector<string>& strs) {
        if (op == OpCode::ADD && (L.type == ValType::STRING || R.type == ValType::STRING)) {
            string sL = (L.type == ValType::STRING) ? strs[L.str_id] : to_string((long long)L.asNum());
            string sR = (R.type == ValType::STRING) ? strs[R.str_id] : to_string((long long)R.asNum());
            strs.push_back(sL + sR);
            return AgdVal::fromStr((int)strs.size() - 1);
        }
        if (L.type == ValType::INT && R.type == ValType::INT && op != OpCode::DIV && op != OpCode::POW) {
            long long li = L.i, ri = R.i;
            switch (op) {
                case OpCode::ADD: return AgdVal::fromInt(li + ri);
                case OpCode::SUB: return AgdVal::fromInt(li - ri);
                case OpCode::MUL: return AgdVal::fromInt(li * ri);
                case OpCode::EQ:  return AgdVal::fromBool(li == ri);
                case OpCode::NEQ: return AgdVal::fromBool(li != ri);
                case OpCode::LT:  return AgdVal::fromBool(li <  ri);
                case OpCode::GT:  return AgdVal::fromBool(li >  ri);
                case OpCode::LTE: return AgdVal::fromBool(li <= ri);
                case OpCode::GTE: return AgdVal::fromBool(li >= ri);
                case OpCode::AND: return AgdVal::fromBool(li != 0 && ri != 0);
                case OpCode::OR:  return AgdVal::fromBool(li != 0 || ri != 0);
                default: break;
            }
        }
        double ld = L.asNum(), rd = R.asNum();
        switch (op) {
            case OpCode::ADD: return AgdVal::fromDouble(ld + rd);
            case OpCode::SUB: return AgdVal::fromDouble(ld - rd);
            case OpCode::MUL: return AgdVal::fromDouble(ld * rd);
            case OpCode::DIV: {
                if (L.type == ValType::INT && R.type == ValType::INT && rd != 0 && (L.i % R.i == 0))
                    return AgdVal::fromInt(L.i / R.i);
                return AgdVal::fromDouble(ld / rd);
            }
            case OpCode::POW: return AgdVal::fromDouble(pow(ld, rd));
            case OpCode::EQ:  return AgdVal::fromBool(ld == rd);
            case OpCode::NEQ: return AgdVal::fromBool(ld != rd);
            case OpCode::LT:  return AgdVal::fromBool(ld <  rd);
            case OpCode::GT:  return AgdVal::fromBool(ld >  rd);
            case OpCode::LTE: return AgdVal::fromBool(ld <= rd);
            case OpCode::GTE: return AgdVal::fromBool(ld >= rd);
            case OpCode::AND: return AgdVal::fromBool(ld != 0.0 && rd != 0.0);
            case OpCode::OR:  return AgdVal::fromBool(ld != 0.0 || rd != 0.0);
            default: return AgdVal::fromInt(0);
        }
    }

public:
    // Pre-allocate VM buffers in constructor so vm.execute() has ZERO allocation overhead!
    vector<AgdVal> globals_buf;
    vector<AgdVal> locals_buf;
    vector<AgdVal> stack_buf;
    vector<CallFrame> call_stack_buf;
    vector<RefBinding> ref_stack;

    BytecodeVM() : globals_buf(256), locals_buf(4096), stack_buf(512), call_stack_buf(512) {
        ios::sync_with_stdio(false); // Speed up Windows terminal cout!
        ref_stack.reserve(128);
    }

    void execute(const BytecodeCompiler& module) {
        if ((int)globals_buf.size() < module.num_globals + 16) {
            globals_buf.resize(module.num_globals + 16);
        }

        const Instruction* __restrict prog = module.code.data();
        const FuncProto* __restrict funcs  = module.funcs.data();
        AgdVal* __restrict globals         = globals_buf.data();
        AgdVal* __restrict locals          = locals_buf.data();
        AgdVal* __restrict stack           = stack_buf.data();
        CallFrame* __restrict call_stack   = call_stack_buf.data();
        vector<string> strs                = module.str_pool;

        int ip = 0, sp = 0, bp = 0, fp = 0, pending_ref_start = 0;

        // 🔥 GCC Direct-Threaded Dispatch Table (Same as CPython & Lua)
        static const void* dispatch_table[] = {
            &&L_CONST_INT, &&L_CONST_DBL, &&L_CONST_BOOL, &&L_CONST_STR,
            &&L_LOAD_GLOBAL, &&L_STORE_GLOBAL, &&L_LOAD_LOCAL, &&L_STORE_LOCAL,
            &&L_ADD_GLOBAL_INT, &&L_ADD_GLOBAL_GLOBAL, &&L_ADD_LOCAL_INT, &&L_ADD_LOCAL_LOCAL,
            &&L_JMP_NOT_LT_GI, &&L_JMP_NOT_LTE_GI, &&L_JMP_NOT_LT_GG, &&L_JMP_NOT_LTE_GG,
            &&L_FOR_STEP_LT_GI, &&L_FOR_STEP_LT_GG,
            &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH,
            &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH,
            &&L_NEG, &&L_NOT,
            &&L_JMP, &&L_JMP_FALSE,
            &&L_BIND_REF, &&L_CALL, &&L_RET, &&L_MATH_NATIVE,
            &&L_PRINT, &&L_INPUT_GLOBAL, &&L_INPUT_LOCAL, &&L_HALT
        };

        const Instruction* inst;
        #define DISPATCH() do { inst = &prog[ip++]; goto *dispatch_table[(uint8_t)inst->op]; } while(0)

        DISPATCH();

        L_CONST_INT:  stack[sp++] = AgdVal::fromInt(inst->imm_i); DISPATCH();
        L_CONST_DBL:  stack[sp++] = AgdVal::fromDouble(inst->imm_d); DISPATCH();
        L_CONST_BOOL: stack[sp++] = AgdVal::fromBool(inst->a != 0); DISPATCH();
        L_CONST_STR:  stack[sp++] = AgdVal::fromStr(inst->a); DISPATCH();

        L_LOAD_GLOBAL:  stack[sp++] = globals[inst->a]; DISPATCH();
        L_STORE_GLOBAL: globals[inst->a] = stack[--sp]; DISPATCH();
        L_LOAD_LOCAL:   stack[sp++] = locals[bp + inst->a]; DISPATCH();
        L_STORE_LOCAL:  locals[bp + inst->a] = stack[--sp]; DISPATCH();

        L_ADD_GLOBAL_INT:
            globals[inst->a].i += inst->imm_i;
            DISPATCH();

        L_ADD_GLOBAL_GLOBAL:
            globals[inst->a].i += globals[inst->b].i;
            DISPATCH();

        L_ADD_LOCAL_INT:
            locals[bp + inst->a].i += inst->imm_i;
            DISPATCH();

        L_ADD_LOCAL_LOCAL:
            locals[bp + inst->a].i += locals[bp + inst->b].i;
            DISPATCH();

        // Fused Register Branches (Zero Stack Overhead)
        L_JMP_NOT_LT_GI:
            if (globals[inst->a].i >= inst->imm_i) ip = inst->b;
            DISPATCH();

        L_JMP_NOT_LTE_GI:
            if (globals[inst->a].i > inst->imm_i) ip = inst->b;
            DISPATCH();

        L_JMP_NOT_LT_GG:
            if (globals[inst->a].i >= globals[inst->c].i) ip = inst->b;
            DISPATCH();

        L_JMP_NOT_LTE_GG:
            if (globals[inst->a].i > globals[inst->c].i) ip = inst->b;
            DISPATCH();

        // 🔥 1-Instruction Loop Footer (Step + Compare + Jump)
        L_FOR_STEP_LT_GI:
            if ((globals[inst->a].i += inst->c) < inst->imm_i) ip = inst->b;
            DISPATCH();

        L_FOR_STEP_LT_GG:
            if ((globals[inst->a].i += inst->c) < globals[inst->b].i) ip = (int)inst->imm_i;
            DISPATCH();

        L_MATH: {
            AgdVal R = stack[--sp];
            AgdVal L = stack[--sp];
            stack[sp++] = mathOp(L, R, inst->op, strs);
            DISPATCH();
        }

        L_NEG:
            if (stack[sp - 1].type == ValType::INT) stack[sp - 1].i = -stack[sp - 1].i;
            else stack[sp - 1].d = -stack[sp - 1].asNum();
            DISPATCH();

        L_NOT:
            stack[sp - 1] = AgdVal::fromBool(!stack[sp - 1].isTruthy());
            DISPATCH();

        L_JMP:
            ip = inst->a;
            DISPATCH();

        L_JMP_FALSE:
            if (!stack[--sp].isTruthy()) ip = inst->a;
            DISPATCH();

        L_BIND_REF: {
            AgdVal* target = (inst->c == 1) ? &locals[bp + inst->b] : &globals[inst->b];
            ref_stack.push_back({inst->a, target});
            DISPATCH();
        }

        L_CALL: {
            const FuncProto& fn = funcs[inst->a];
            int argc = inst->b;
            bool keep_ret = (inst->c == 1);
            int ref_cnt = (int)ref_stack.size() - pending_ref_start;
            int new_bp = (fp == 0) ? 0 : (bp + 32);

            for (int i = argc - 1; i >= 0; i--) {
                AgdVal arg_val = stack[--sp];
                if (i < fn.param_count) locals[new_bp + i] = arg_val;
            }

            call_stack[fp++] = {ip, bp, pending_ref_start, ref_cnt, keep_ret};
            pending_ref_start = (int)ref_stack.size();
            bp = new_bp;
            ip = fn.entry_ip;
            DISPATCH();
        }

        L_RET: {
            AgdVal ret_val = (inst->a == 1) ? stack[--sp] : AgdVal::fromInt(0);
            if (fp == 0) return;

            const CallFrame& frame = call_stack[--fp];
            for (int i = 0; i < frame.ref_count; i++) {
                const RefBinding& rb = ref_stack[frame.ref_start + i];
                *(rb.target_ptr) = locals[bp + rb.param_idx];
            }
            ref_stack.resize(frame.ref_start);
            pending_ref_start = frame.ref_start;

            bp = frame.caller_bp;
            ip = frame.return_ip;
            if (frame.keep_return) stack[sp++] = ret_val;
            DISPATCH();
        }

        L_MATH_NATIVE: {
            int math_id = inst->a, argc = inst->b;
            bool keep = (inst->c == 1);
            double res = 0.0;
            if (math_id == 1) { for (int i = 0; i < argc; i++) res += stack[--sp].asNum(); }
            else if (math_id == 2) {
                double sub_sum = 0;
                for (int i = 0; i < argc - 1; i++) sub_sum += stack[--sp].asNum();
                res = stack[--sp].asNum() - sub_sum;
            } else if (math_id == 3) {
                res = 1.0;
                for (int i = 0; i < argc; i++) res *= stack[--sp].asNum();
            } else if (math_id == 4) {
                double denom = stack[--sp].asNum(), num = stack[--sp].asNum();
                res = (denom != 0.0) ? (num / denom) : 0.0;
            } else {
                double x = (argc > 0) ? stack[--sp].asNum() : 0.0;
                if (math_id == 5) res = x * x;
                else if (math_id == 6) res = (x >= 0) ? sqrt(x) : 0.0;
                else if (math_id == 7) res = abs(x);
                else if (math_id == 8) res = floor(x + 0.5);
                else if (math_id == 9) res = ceil(x);
                else if (math_id == 10) res = floor(x);
            }
            if (keep) {
                if (res == floor(res) && abs(res) < 9e15) stack[sp++] = AgdVal::fromInt((long long)res);
                else stack[sp++] = AgdVal::fromDouble(res);
            }
            DISPATCH();
        }

        L_PRINT: {
            AgdVal v = stack[--sp];
            if (v.type == ValType::INT) cout << v.i << "\n";
            else if (v.type == ValType::DOUBLE) cout << v.d << "\n";
            else if (v.type == ValType::BOOL) cout << (v.b ? "true" : "false") << "\n";
            else if (v.type == ValType::STRING) cout << strs[v.str_id] << "\n";
            DISPATCH();
        }

        L_INPUT_GLOBAL:
        L_INPUT_LOCAL: {
            AgdVal& target = (inst->op == OpCode::INPUT_LOCAL) ? locals[bp + inst->a] : globals[inst->a];
            if (target.type == ValType::STRING) {
                string s; cin >> ws; getline(cin, s);
                strs.push_back(s);
                target = AgdVal::fromStr((int)strs.size() - 1);
            } else if (target.type == ValType::INT) {
                long long x; cin >> x; target = AgdVal::fromInt(x);
            } else {
                double x; cin >> x; target = AgdVal::fromDouble(x);
            }
            DISPATCH();
        }

        L_HALT:
            cout << flush;
            return;

        #undef DISPATCH
    }
};

