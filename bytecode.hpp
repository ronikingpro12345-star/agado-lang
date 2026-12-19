#pragma once
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <numeric>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include "ast.hpp"
#include "agd_gui.hpp"

using namespace std;

//=====================================================
// 1. TAGGED VM VALUE (16 Bytes - With Lobster Ownership Flag)
//=====================================================
enum class ValType : uint8_t {
    INT, DOUBLE, BOOL, STRING, LIST, OBJECT, FUNCTION,
    STACK, PQ, MAP
};

struct AgdVal {
    ValType type = ValType::INT;
    bool is_untyped = false;
    bool is_owned = false; // Lobster CTRC: true = fresh owned allocation/move, false = borrowed
    union {
        long long i;
        double d;
        bool b;
        int str_id;
        int list_id;
        int obj_id;
        int func_id;
        int stack_id;
        int pq_id;
        int map_id;
    };

    AgdVal() : type(ValType::INT), is_untyped(false), is_owned(false), i(0) {}

    static inline AgdVal fromInt(long long v, bool untyped = false) {
        AgdVal x; x.type = ValType::INT; x.is_untyped = untyped; x.is_owned = false; x.i = v; return x;
    }
    static inline AgdVal fromDouble(double v) {
        AgdVal x; x.type = ValType::DOUBLE; x.is_untyped = false; x.is_owned = false; x.d = v; return x;
    }
    static inline AgdVal fromBool(bool v) {
        AgdVal x; x.type = ValType::BOOL; x.is_untyped = false; x.is_owned = false; x.b = v; return x;
    }
    static inline AgdVal fromStr(int id) {
        AgdVal x; x.type = ValType::STRING; x.is_untyped = false; x.is_owned = false; x.str_id = id; return x;
    }
    static inline AgdVal fromList(int id, bool owned = false) {
        AgdVal x; x.type = ValType::LIST; x.is_untyped = false; x.is_owned = owned; x.list_id = id; return x;
    }
    static inline AgdVal fromObj(int id, bool owned = false) {
        AgdVal x; x.type = ValType::OBJECT; x.is_untyped = false; x.is_owned = owned; x.obj_id = id; return x;
    }
    static inline AgdVal fromFunc(int id) {
        AgdVal x; x.type = ValType::FUNCTION; x.is_untyped = false; x.is_owned = false; x.func_id = id; return x;
    }
    static inline AgdVal fromStack(int id, bool owned = false) {
        AgdVal x; x.type = ValType::STACK; x.is_untyped = false; x.is_owned = owned; x.stack_id = id; return x;
    }
    static inline AgdVal fromPQ(int id, bool owned = false) {
        AgdVal x; x.type = ValType::PQ; x.is_untyped = false; x.is_owned = owned; x.pq_id = id; return x;
    }
    static inline AgdVal fromMap(int id, bool owned = false) {
        AgdVal x; x.type = ValType::MAP; x.is_untyped = false; x.is_owned = owned; x.map_id = id; return x;
    }

    inline bool isHeapType() const {
        return type == ValType::LIST || type == ValType::OBJECT ||
               type == ValType::STACK || type == ValType::PQ || type == ValType::MAP;
    }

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

    inline bool equals(const AgdVal& o, const vector<string>& strs) const {
        if (type == ValType::STRING && o.type == ValType::STRING)
            return strs[str_id] == strs[o.str_id];
        if (type == ValType::STRING || o.type == ValType::STRING)
            return false;
        if (type == ValType::LIST || o.type == ValType::LIST)
            return type == o.type && list_id == o.list_id;
        if (type == ValType::STACK || o.type == ValType::STACK)
            return type == o.type && stack_id == o.stack_id;
        if (type == ValType::PQ || o.type == ValType::PQ)
            return type == o.type && pq_id == o.pq_id;
        if (type == ValType::MAP || o.type == ValType::MAP)
            return type == o.type && map_id == o.map_id;
        if (type == ValType::OBJECT || o.type == ValType::OBJECT)
            return type == o.type && obj_id == o.obj_id;
        if (type == ValType::FUNCTION || o.type == ValType::FUNCTION)
            return type == o.type && func_id == o.func_id;
        if (type == ValType::INT && o.type == ValType::INT)
            return i == o.i;
        return asNum() == o.asNum();
    }
};

//=====================================================
// 2. VM OPCODES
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
    FREE_GLOBAL,
    FREE_LOCAL,

    ADD_GLOBAL_INT,
    ADD_GLOBAL_GLOBAL,
    ADD_LOCAL_INT,
    ADD_LOCAL_LOCAL,

    JMP_NOT_LT_GI,
    JMP_NOT_LTE_GI,
    JMP_NOT_LT_GG,
    JMP_NOT_LTE_GG,

    FOR_STEP_LT_GI,
    FOR_STEP_LT_GG,

    ADD, SUB, MUL, DIV, POW,
    EQ, NEQ, LT, GT, LTE, GTE, AND, OR,
    NEG, NOT,

    JMP,
    JMP_FALSE,

    BIND_REF,
    CALL,
    RET,
    MATH_NATIVE,
    ALGO_NATIVE,
    GUI_NATIVE,

    PRINT,
    INPUT_GLOBAL,
    INPUT_LOCAL,

    LIST_NEW,
    LIST_GET,
    LIST_SET,
    LIST_METHOD,

    OBJ_NEW,
    OBJ_GET,
    OBJ_SET,
    OBJ_CALL,
    CONST_FUNC,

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
// 3. BYTECODE COMPILER (Lazy Static Module Linker + Lobster Lifetime)
//=====================================================
class BytecodeCompiler {
    struct LoopCtx {
        vector<int> break_jumps;
        vector<int> continue_jumps;
        vector<pair<int, bool>> loop_vars; // {slot, is_local} declared inside loop
    };

    struct ModuleIndex {
        int mod_id = 0;
        string canonical_path;
        string dir = ".";
        vector<string> tokens;
        unordered_map<string, pair<int, int>> func_slices; // name -> [start, end)
        unordered_map<string, pair<int, int>> var_slices;  // name -> [start, end)
        vector<pair<string, string>> raw_imports;          // {path, alias}
        vector<pair<string, string>> raw_usings;           // {lib, alias}
        unordered_map<string, int> imports;                // alias -> mod_id
        unordered_map<string, string> active_libs;
        unordered_map<string, string> lib_aliases;
        bool deps_prepared = false;
    };

    struct PendingFunc {
        int mod_id;
        int fid;
        FunctionNode* ast;
    };

    struct PendingGlobal {
        int mod_id;
        string name;
        int start_tok;
    };

    unordered_map<string, int> global_slots; // key: "<mod_id>#<name>"
    unordered_map<string, int> local_slots;
    unordered_map<string, int> func_ids;     // key: "<mod_id>#<name>"

    vector<unique_ptr<ModuleIndex>> modules;
    unordered_map<string, int> path_to_mod_id;
    vector<PendingFunc> pending_funcs;
    vector<PendingGlobal> pending_globals;
    unordered_map<string, uint8_t> global_init_state; // 1 = visiting, 2 = emitted

    int current_mod_id = 0;
    bool in_function = false;
    bool current_fn_captures_global = false;
    vector<LoopCtx> loop_stack;

    static inline string modKey(int mid, const string& name) {
        return to_string(mid) + "#" + name;
    }

    static string normalizeLibName(const string& raw) {
        if (raw == "algorithum" || raw == "algorithumn" || raw == "algorithm" || raw == "algo")
            return "algo";
        return raw;
    }

    static string stripQuotes(const string& s) {
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
            return s.substr(1, s.size() - 2);
        return s;
    }

    static string defaultAliasFromPath(const string& raw_path) {
        size_t sl = raw_path.find_last_of("/\\");
        string alias = (sl == string::npos) ? raw_path : raw_path.substr(sl + 1);
        if (alias.size() > 4 && alias.substr(alias.size() - 4) == ".agd")
            alias = alias.substr(0, alias.size() - 4);
        return alias;
    }

    void indexModuleTokens(ModuleIndex& mod) {
        const auto& toks = mod.tokens;
        int brace_depth = 0, paren_depth = 0, stmt_start = 0;

        auto recordSlice = [&](int s, int e) {
            if (s >= e) return;
            const string& kw = toks[s];
            if ((kw == "func:" || kw == "func") && s + 1 < e) {
                mod.func_slices[toks[s + 1]] = {s, e};
            } else if (kw == "let:" || kw == "list:") {
                int eq = -1;
                for (int k = s + 1; k < e; k++) {
                    if (toks[k] == "=") { eq = k; break; }
                }
                string vname = "";
                if (eq != -1 && eq - 1 > s) vname = toks[eq - 1];
                else if (e - 1 > s) vname = toks[e - 1];
                if (!vname.empty()) mod.var_slices[vname] = {s, e};
            } else if (kw == "using:" && s + 1 < e) {
                string lib = toks[s + 1];
                string alias = (s + 3 < e && toks[s + 2] == "as") ? toks[s + 3] : "";
                mod.raw_usings.push_back({lib, alias});
            } else if (kw == "import:" && s + 1 < e) {
                string rp = stripQuotes(toks[s + 1]);
                string alias = (s + 3 < e && toks[s + 2] == "as")
                               ? toks[s + 3]
                               : defaultAliasFromPath(rp);
                mod.raw_imports.push_back({rp, alias});
            }
            // Stray top-level op:, ip:, loops, calls are ignored on import
        };

        for (int i = 0; i < (int)toks.size(); i++) {
            const string& t = toks[i];
            if (t == "(") paren_depth++;
            else if (t == ")") { if (paren_depth > 0) paren_depth--; }
            else if (t == "{") brace_depth++;
            else if (t == "}") {
                if (brace_depth > 0) brace_depth--;
                if (brace_depth == 0) {
                    recordSlice(stmt_start, i + 1);
                    stmt_start = i + 1;
                }
                continue;
            }
            if (t == ";" && brace_depth == 0 && paren_depth == 0) {
                if (stmt_start < i && (toks[stmt_start] == "for:" || toks[stmt_start] == "for"))
                    continue;
                recordSlice(stmt_start, i);
                stmt_start = i + 1;
            }
        }
        if (stmt_start < (int)toks.size()) {
            recordSlice(stmt_start, (int)toks.size());
        }
    }

    int loadOrIndexModule(const string& raw_path, const string& base_dir) {
        namespace fs = std::filesystem;
        fs::path p(raw_path);
        if (p.extension().empty()) p += ".agd";
        fs::path full = p.is_absolute() ? p : (fs::path(base_dir) / p);

        error_code ec;
        fs::path canon = fs::weakly_canonical(full, ec);
        string key = ec ? full.lexically_normal().string() : canon.string();

        auto it = path_to_mod_id.find(key);
        if (it != path_to_mod_id.end()) return it->second;

        ifstream fin(full);
        if (!fin) {
            cout << "VM Compile Error: Cannot open imported file '" << full.string() << "'\n";
            has_error = true;
            return -1;
        }

        int mid = (int)modules.size();
        auto mod = make_unique<ModuleIndex>();
        mod->mod_id = mid;
        mod->canonical_path = key;
        mod->dir = full.parent_path().empty() ? "." : full.parent_path().string();

        string line;
        while (getline(fin, line)) {
            if (!line.empty()) tokenizeLine(line, mod->tokens);
        }
        fin.close();

        indexModuleTokens(*mod);
        path_to_mod_id[key] = mid;
        modules.push_back(std::move(mod));
        return mid;
    }

    void prepareModuleDeps(int mid) {
        if (modules[mid]->deps_prepared) return;
        modules[mid]->deps_prepared = true;

        auto raw_usings = modules[mid]->raw_usings;
        for (const auto& u : raw_usings) {
            string norm = normalizeLibName(u.first);
            if (norm == "ioput" || norm == "math" || norm == "algo" || norm == "gui") {
                modules[mid]->active_libs[norm] = u.second;
                if (!u.second.empty()) modules[mid]->lib_aliases[u.second] = norm;
            }
        }

        auto raw_imps = modules[mid]->raw_imports;
        string base_dir = modules[mid]->dir;
        for (const auto& imp : raw_imps) {
            int sub_mid = loadOrIndexModule(imp.first, base_dir);
            if (sub_mid >= 0) modules[mid]->imports[imp.second] = sub_mid;
        }
    }

    int ensureImportedFunc(int mid, const string& name) {
        string key = modKey(mid, name);
        auto it = func_ids.find(key);
        if (it != func_ids.end()) return it->second;

        auto sit = modules[mid]->func_slices.find(name);
        if (sit == modules[mid]->func_slices.end()) {
            cout << "VM Compile Error: Function '" << name << "' not found in module '"
                 << modules[mid]->canonical_path << "'\n";
            has_error = true;
            return -1;
        }

        vector<string> slice(
            modules[mid]->tokens.begin() + sit->second.first,
            modules[mid]->tokens.begin() + sit->second.second
        );
        ASTParser parser;
        StatementNode* stmt = parser.parseStatement(slice);
        auto* fn = dynamic_cast<FunctionNode*>(stmt);
        if (!fn) {
            delete stmt;
            cout << "VM Compile Error: Failed to parse imported function '" << name << "'\n";
            has_error = true;
            return -1;
        }

        int fid = (int)funcs.size();
        func_ids[key] = fid;
        funcs.push_back({fn->name, 0, (int)fn->params.size(), 0, fn->capture_global, fn->is_ref_param});
        pending_funcs.push_back({mid, fid, fn});
        return fid;
    }

    int ensureImportedGlobal(int mid, const string& name) {
        string key = modKey(mid, name);
        auto it = global_slots.find(key);
        if (it != global_slots.end()) return it->second;

        auto sit = modules[mid]->var_slices.find(name);
        if (sit == modules[mid]->var_slices.end()) {
            cout << "VM Compile Error: Variable '" << name << "' not found in module '"
                 << modules[mid]->canonical_path << "'\n";
            has_error = true;
            return -1;
        }

        int slot = (int)global_slots.size();
        global_slots[key] = slot;
        pending_globals.push_back({mid, name, sit->second.first});
        return slot;
    }

    void collectExprGlobalDeps(ASTNode* node, int mid, vector<pair<int, string>>& out) {
        if (!node) return;
        switch (node->type) {
            case NodeType::Variable: {
                string vname = static_cast<VariableNode*>(node)->name;
                size_t dot = vname.find('.');
                if (dot != string::npos) {
                    string pfx = vname.substr(0, dot);
                    string rest = vname.substr(dot + 1);
                    size_t d2 = rest.find('.');
                    string mem = (d2 == string::npos) ? rest : rest.substr(0, d2);
                    auto iit = modules[mid]->imports.find(pfx);
                    if (iit != modules[mid]->imports.end()) {
                        if (modules[iit->second]->var_slices.count(mem))
                            out.push_back({iit->second, mem});
                    } else if (modules[mid]->var_slices.count(pfx)) {
                        out.push_back({mid, pfx});
                    }
                } else if (modules[mid]->var_slices.count(vname)) {
                    out.push_back({mid, vname});
                }
                break;
            }
            case NodeType::ListIndex: {
                auto li = static_cast<ListIndexNode*>(node);
                size_t dot = li->name.find('.');
                if (dot != string::npos) {
                    string pfx = li->name.substr(0, dot);
                    string mem = li->name.substr(dot + 1);
                    auto iit = modules[mid]->imports.find(pfx);
                    if (iit != modules[mid]->imports.end() && modules[iit->second]->var_slices.count(mem))
                        out.push_back({iit->second, mem});
                } else if (modules[mid]->var_slices.count(li->name)) {
                    out.push_back({mid, li->name});
                }
                collectExprGlobalDeps(li->index, mid, out);
                break;
            }
            case NodeType::Binary: {
                auto b = static_cast<BinaryNode*>(node);
                collectExprGlobalDeps(b->left, mid, out);
                collectExprGlobalDeps(b->right, mid, out);
                break;
            }
            case NodeType::Unary:
                collectExprGlobalDeps(static_cast<UnaryNode*>(node)->child, mid, out);
                break;
            case NodeType::ListLiteral:
                for (auto e : static_cast<ListLiteralNode*>(node)->elements)
                    collectExprGlobalDeps(e, mid, out);
                break;
            case NodeType::Call: {
                auto c = static_cast<CallNode*>(node);
                size_t dot = c->name.find('.');
                if (dot != string::npos) {
                    string pfx = c->name.substr(0, dot);
                    string rest = c->name.substr(dot + 1);
                    size_t d2 = rest.find('.');
                    auto iit = modules[mid]->imports.find(pfx);
                    if (iit != modules[mid]->imports.end() && d2 != string::npos) {
                        string mem = rest.substr(0, d2);
                        if (modules[iit->second]->var_slices.count(mem))
                            out.push_back({iit->second, mem});
                    } else if (modules[mid]->var_slices.count(pfx)) {
                        out.push_back({mid, pfx});
                    }
                }
                for (auto a : c->args) collectExprGlobalDeps(a, mid, out);
                break;
            }
            default: break;
        }
    }

    void emitGlobalInitRecursive(int mid, const string& name) {
        if (mid == 0 || has_error) return;
        string key = modKey(mid, name);
        if (global_init_state[key] != 0) return; // Already visiting or emitted
        global_init_state[key] = 1;

        prepareModuleDeps(mid);
        if (has_error) return;

        int slot = ensureImportedGlobal(mid, name);
        if (slot < 0 || has_error) return;

        auto range = modules[mid]->var_slices[name];
        vector<string> slice(
            modules[mid]->tokens.begin() + range.first,
            modules[mid]->tokens.begin() + range.second
        );
        ASTParser parser;
        StatementNode* stmt = parser.parseStatement(slice);
        auto* decl = dynamic_cast<DeclareNode*>(stmt);

        if (decl) {
            vector<pair<int, string>> deps;
            collectExprGlobalDeps(decl->value, mid, deps);
            for (const auto& dep : deps) {
                emitGlobalInitRecursive(dep.first, dep.second);
                if (has_error) { delete stmt; return; }
            }

            current_mod_id = mid;
            in_function = false;
            current_fn_captures_global = false;
            compileExpr(decl->value);
            emit(OpCode::STORE_GLOBAL, slot);
        }

        delete stmt;
        global_init_state[key] = 2;
    }

    int getOrCreateGlobal(const string& name) {
        string key = modKey(current_mod_id, name);
        auto it = global_slots.find(key);
        if (it != global_slots.end()) return it->second;
        int id = (int)global_slots.size();
        global_slots[key] = id;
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
        string gkey = modKey(current_mod_id, name);
        bool exists_in_mod_global =
            global_slots.count(gkey) ||
            (current_mod_id != 0 && modules[current_mod_id]->var_slices.count(name));

        if (in_function) {
            auto it = local_slots.find(name);
            if (it != local_slots.end()) { slot_out = it->second; return true; }
            if (current_fn_captures_global) {
                auto git = global_slots.find(gkey);
                if (git != global_slots.end()) { slot_out = git->second; return false; }
                if (current_mod_id != 0 && modules[current_mod_id]->var_slices.count(name)) {
                    slot_out = ensureImportedGlobal(current_mod_id, name);
                    return false;
                }
            } else if (exists_in_mod_global) {
                cout << "VM Compile Error: Isolated function [] cannot access global '" << name << "'\n";
                has_error = true; slot_out = 0; return true;
            }
            if (create_if_missing) { slot_out = getOrCreateLocal(name); return true; }
            cout << "VM Compile Error: Undeclared local variable '" << name << "'\n";
            has_error = true; slot_out = 0; return true;
        } else {
            if (create_if_missing) { slot_out = getOrCreateGlobal(name); return false; }
            auto git = global_slots.find(gkey);
            if (git != global_slots.end()) { slot_out = git->second; return false; }
            if (current_mod_id != 0 && modules[current_mod_id]->var_slices.count(name)) {
                slot_out = ensureImportedGlobal(current_mod_id, name);
                return false;
            }
            cout << "VM Compile Error: Undeclared variable '" << name << "'\n";
            has_error = true; slot_out = 0; return false;
        }
    }

    void emitLoopScopeCleanup() {
        if (loop_stack.empty()) return;
        const auto& vars = loop_stack.back().loop_vars;
        for (int i = (int)vars.size() - 1; i >= 0; i--) {
            emit(vars[i].second ? OpCode::FREE_LOCAL : OpCode::FREE_GLOBAL, vars[i].first);
        }
    }

    int addString(const string& s) {
        for (int i = 0; i < (int)str_pool.size(); i++) {
            if (str_pool[i] == s) return i;
        }
        str_pool.push_back(s);
        return (int)str_pool.size() - 1;
    }

    int emit(OpCode op, int a = 0, int b = 0, int c = 0, long long imm_i = 0) {
        code.push_back({op, a, b, c, imm_i, 0.0});
        return (int)code.size() - 1;
    }

    int emitInt(long long val, int is_untyped = 0) {
        code.push_back({OpCode::CONST_INT, is_untyped, 0, 0, val, 0.0});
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

    int getAlgoNativeId(const string& fn) {
        if (fn == "max")            return 1;
        if (fn == "min")            return 2;
        if (fn == "gcd")            return 3;
        if (fn == "lcm")            return 4;
        if (fn == "list")           return 5;
        if (fn == "stack")          return 6;
        if (fn == "pq" || fn == "max_pq" || fn == "priority_queue") return 7;
        if (fn == "min_pq")         return 8;
        if (fn == "map" || fn == "dict") return 9;
        if (fn == "sort")           return 10;
        if (fn == "sort_desc")      return 11;
        if (fn == "reverse")        return 12;
        if (fn == "binary_search")  return 13;
        if (fn == "lower_bound")    return 14;
        if (fn == "upper_bound")    return 15;
        if (fn == "sum")            return 16;
        if (fn == "count")          return 17;
        if (fn == "find")           return 18;
        if (fn == "swap")           return 19;
        return 0;
    }

    int getGuiNativeId(const string& fn) {
        if (fn == "window")        return 1;
        if (fn == "is_open")       return 2;
        if (fn == "poll")          return 3;
        if (fn == "clear")         return 4;
        if (fn == "rect")          return 5;
        if (fn == "rect_outline")  return 6;
        if (fn == "round_rect")    return 7;
        if (fn == "line")          return 8;
        if (fn == "circle")        return 9;
        if (fn == "text")          return 10;
        if (fn == "present")       return 11;
        if (fn == "mouse_x")       return 12;
        if (fn == "mouse_y")       return 13;
        if (fn == "mouse_down")    return 14;
        if (fn == "mouse_clicked") return 15;
        if (fn == "key_down")      return 16;
        if (fn == "last_key")      return 17;
        if (fn == "sleep_ms")      return 18;
        if (fn == "close")         return 19;
        return 0;
    }

    int getContainerMethodId(const string& fn) {
        if (fn == "emplace")                             return 1;
        if (fn == "emplace_back"  || fn == "push_back")  return 2;
        if (fn == "emplace_front" || fn == "push_front") return 3;
        if (fn == "size"          || fn == "length")     return 4;
        if (fn == "find")                                return 5;
        if (fn == "pop_back")                            return 6;
        if (fn == "pop_front")                           return 7;
        if (fn == "front")                               return 8;
        if (fn == "back")                                return 9;
        if (fn == "at"            || fn == "get")        return 10;
        if (fn == "set"           || fn == "put")        return 11;
        if (fn == "erase"         || fn == "remove")     return 12;
        if (fn == "clear")                               return 13;
        if (fn == "empty")                               return 14;
        if (fn == "sort")                                return 15;
        if (fn == "reverse")                             return 16;
        if (fn == "count")                               return 17;
        if (fn == "contains"      || fn == "has")        return 18;
        if (fn == "resize")                              return 19;
        if (fn == "swap")                                return 20;
        if (fn == "insert")                              return 21;
        if (fn == "clone"         || fn == "copy")       return 22;
        if (fn == "push")                                return 23;
        if (fn == "pop")                                 return 24;
        if (fn == "top"           || fn == "peek")       return 25;
        if (fn == "keys")                                return 26;
        if (fn == "values")                              return 27;
        if (fn == "sort_desc")                           return 28;
        if (fn == "binary_search")                       return 29;
        if (fn == "lower_bound")                         return 30;
        if (fn == "upper_bound")                         return 31;
        return 0;
    }

    void emitLibraryCall(const string& raw_lib, const string& fn, CallNode* call, bool keep_result) {
        string lib = normalizeLibName(raw_lib);
        if (lib == "math") {
            int math_id = getMathNativeId(fn);
            if (math_id == 0) {
                cout << "VM Compile Error: Unknown function '" << fn << "' in math library\n";
                has_error = true; return;
            }
            for (auto arg : call->args) compileExpr(arg);
            emit(OpCode::MATH_NATIVE, math_id, (int)call->args.size(), keep_result ? 1 : 0);
            return;
        }
        if (lib == "algo") {
            int algo_id = getAlgoNativeId(fn);
            if (algo_id == 0) {
                cout << "VM Compile Error: Unknown function '" << fn << "' in algorithum library\n";
                has_error = true; return;
            }
            for (auto arg : call->args) compileExpr(arg);
            emit(OpCode::ALGO_NATIVE, algo_id, (int)call->args.size(), keep_result ? 1 : 0);
            return;
        }
        if (lib == "gui") {
            int gui_id = getGuiNativeId(fn);
            if (gui_id == 0) {
                cout << "VM Compile Error: Unknown function '" << fn << "' in gui library\n";
                has_error = true; return;
            }
            for (auto arg : call->args) compileExpr(arg);
            emit(OpCode::GUI_NATIVE, gui_id, (int)call->args.size(), keep_result ? 1 : 0);
            return;
        }
    }

    void emitUserCall(int fid, CallNode* call, bool keep_result) {
        if (fid < 0 || has_error) return;
        for (auto arg : call->args) compileExpr(arg);
        if (has_error) return;

        // Copy by value after compiling args (lazy arg compilation may grow `funcs`)
        FuncProto proto = funcs[fid];
        for (size_t i = 0; i < call->args.size() && i < proto.is_ref_param.size(); i++) {
            if (proto.is_ref_param[i] && call->args[i]->type == NodeType::Variable) {
                string vname = static_cast<VariableNode*>(call->args[i])->name;
                int slot = 0;
                bool is_loc = false;
                size_t dot = vname.find('.');
                if (dot != string::npos) {
                    string pfx = vname.substr(0, dot);
                    string mem = vname.substr(dot + 1);
                    auto iit = modules[current_mod_id]->imports.find(pfx);
                    if (iit != modules[current_mod_id]->imports.end() && mem.find('.') == string::npos) {
                        slot = ensureImportedGlobal(iit->second, mem);
                        is_loc = false;
                    } else {
                        continue;
                    }
                } else {
                    is_loc = resolveVar(vname, slot, false);
                }
                emit(OpCode::BIND_REF, (int)i, slot, is_loc ? 1 : 0);
            }
        }
        emit(OpCode::CALL, fid, (int)call->args.size(), keep_result ? 1 : 0);
    }

    void compileCall(CallNode* call, bool keep_result) {
        auto& active_libs = modules[current_mod_id]->active_libs;
        auto& lib_aliases = modules[current_mod_id]->lib_aliases;

        size_t colon = call->name.find("::");
        if (colon != string::npos) {
            string prefix = call->name.substr(0, colon);
            string fn     = call->name.substr(colon + 2);

            auto ait = lib_aliases.find(prefix);
            if (ait != lib_aliases.end()) {
                emitLibraryCall(ait->second, fn, call, keep_result);
                return;
            }

            string norm_lib = normalizeLibName(prefix);
            if (!active_libs.count(norm_lib)) {
                cout << "VM Compile Error: Library not included: " << prefix << "\n";
                has_error = true; return;
            }
            emitLibraryCall(norm_lib, fn, call, keep_result);
            return;
        }

        size_t dot = call->name.find('.');
        if (dot != string::npos) {
            string prefix = call->name.substr(0, dot);
            string rest   = call->name.substr(dot + 1);

            // 1. Check imported module alias first (`mod.func()`, `mod.arr.push()`, `mod.obj.m()`)
            auto iit = modules[current_mod_id]->imports.find(prefix);
            if (iit != modules[current_mod_id]->imports.end()) {
                int target_mid = iit->second;
                size_t dot2 = rest.find('.');
                if (dot2 == string::npos) {
                    int fid = ensureImportedFunc(target_mid, rest);
                    emitUserCall(fid, call, keep_result);
                    return;
                } else {
                    string var_name = rest.substr(0, dot2);
                    string tail     = rest.substr(dot2 + 1);
                    int slot = ensureImportedGlobal(target_mid, var_name);
                    if (slot < 0) return;

                    size_t last_dot = tail.rfind('.');
                    if (last_dot == string::npos) {
                        int mid = getContainerMethodId(tail);
                        if (mid != 0) {
                            for (auto arg : call->args) compileExpr(arg);
                            emit(OpCode::LIST_METHOD, mid, slot, keep_result ? 1 : 0, (long long)call->args.size());
                            return;
                        }
                        for (auto arg : call->args) compileExpr(arg);
                        emit(OpCode::LOAD_GLOBAL, slot);
                        emit(OpCode::OBJ_CALL, addString(tail), (int)call->args.size(), keep_result ? 1 : 0);
                        return;
                    } else {
                        for (auto arg : call->args) compileExpr(arg);
                        emit(OpCode::LOAD_GLOBAL, slot);
                        size_t pos = 0, nd;
                        while ((nd = tail.find('.', pos)) != string::npos) {
                            emit(OpCode::OBJ_GET, addString(tail.substr(pos, nd - pos)));
                            pos = nd + 1;
                        }
                        emit(OpCode::OBJ_CALL, addString(tail.substr(pos)), (int)call->args.size(), keep_result ? 1 : 0);
                        return;
                    }
                }
            }

            // 2. Local or current-module global container/object variable
            int slot = 0;
            bool is_var = false, is_loc = false;
            string gkey = modKey(current_mod_id, prefix);
            if (in_function && local_slots.count(prefix)) {
                slot = local_slots[prefix]; is_var = true; is_loc = true;
            } else if (!in_function || current_fn_captures_global) {
                if (global_slots.count(gkey)) {
                    slot = global_slots[gkey]; is_var = true; is_loc = false;
                } else if (current_mod_id != 0 && modules[current_mod_id]->var_slices.count(prefix)) {
                    slot = ensureImportedGlobal(current_mod_id, prefix);
                    is_var = (slot >= 0); is_loc = false;
                }
            }

            if (is_var) {
                int mid = getContainerMethodId(rest);
                if (mid != 0) {
                    for (auto arg : call->args) compileExpr(arg);
                    int flags = (is_loc ? 2 : 0) | (keep_result ? 1 : 0);
                    emit(OpCode::LIST_METHOD, mid, slot, flags, (long long)call->args.size());
                    return;
                } else {
                    for (auto arg : call->args) compileExpr(arg);
                    VariableNode temp_obj(prefix);
                    compileExpr(&temp_obj);
                    emit(OpCode::OBJ_CALL, addString(rest), (int)call->args.size(), keep_result ? 1 : 0);
                    return;
                }
            }

            // 3. Built-in library alias / name
            auto ait = lib_aliases.find(prefix);
            if (ait != lib_aliases.end()) {
                emitLibraryCall(ait->second, rest, call, keep_result);
                return;
            }

            string norm_lib = normalizeLibName(prefix);
            if (active_libs.count(norm_lib)) {
                emitLibraryCall(norm_lib, rest, call, keep_result);
                return;
            }

            cout << "VM Compile Error: Unknown variable, module, or library '" << prefix << "'\n";
            has_error = true;
            return;
        }

        // Bare function call inside current module
        string fkey = modKey(current_mod_id, call->name);
        auto it = func_ids.find(fkey);
        int fid = -1;
        if (it != func_ids.end()) {
            fid = it->second;
        } else if (current_mod_id != 0 && modules[current_mod_id]->func_slices.count(call->name)) {
            fid = ensureImportedFunc(current_mod_id, call->name);
        }

        if (fid < 0) {
            if (active_libs.count("algo") && active_libs["algo"].empty() && getAlgoNativeId(call->name) != 0) {
                emitLibraryCall("algo", call->name, call, keep_result);
                return;
            }
            if (active_libs.count("math") && active_libs["math"].empty() && getMathNativeId(call->name) != 0) {
                emitLibraryCall("math", call->name, call, keep_result);
                return;
            }
            if (active_libs.count("gui") && active_libs["gui"].empty() && getGuiNativeId(call->name) != 0) {
                emitLibraryCall("gui", call->name, call, keep_result);
                return;
            }
            cout << "VM Compile Error: Function not found: " << call->name << "\n";
            has_error = true; return;
        }

        emitUserCall(fid, call, keep_result);
    }

    void compileExpr(ASTNode* node) {
        if (!node) { emitInt(0, 1); return; }

        switch (node->type) {
            case NodeType::Number: {
                auto num = static_cast<NumberNode*>(node);
                double v = num->value;
                if (!num->is_float && v == floor(v) && abs(v) < 9e15) emitInt((long long)v);
                else emitDbl(v);
                break;
            }
            case NodeType::Bool:
                emit(OpCode::CONST_BOOL, static_cast<BoolNode*>(node)->value ? 1 : 0);
                break;
            case NodeType::String:
                emit(OpCode::CONST_STR, addString(static_cast<StringNode*>(node)->value));
                break;
            case NodeType::ObjectNew:
                emit(OpCode::OBJ_NEW);
                break;
            case NodeType::Variable: {
                string vname = static_cast<VariableNode*>(node)->name;

                size_t dot = vname.find('.');
                if (dot != string::npos) {
                    string prefix = vname.substr(0, dot);
                    string rest   = vname.substr(dot + 1);

                    // Check imported module symbol (`mod.x`, `mod.fn`, `mod.obj.field`)
                    auto iit = modules[current_mod_id]->imports.find(prefix);
                    if (iit != modules[current_mod_id]->imports.end()) {
                        int target_mid = iit->second;
                        size_t d2 = rest.find('.');
                        string mem = (d2 == string::npos) ? rest : rest.substr(0, d2);

                        if (modules[target_mid]->var_slices.count(mem) ||
                            global_slots.count(modKey(target_mid, mem))) {
                            int slot = ensureImportedGlobal(target_mid, mem);
                            emit(OpCode::LOAD_GLOBAL, slot);
                            if (d2 != string::npos) {
                                size_t pos = d2 + 1, nd;
                                while ((nd = rest.find('.', pos)) != string::npos) {
                                    emit(OpCode::OBJ_GET, addString(rest.substr(pos, nd - pos)));
                                    pos = nd + 1;
                                }
                                emit(OpCode::OBJ_GET, addString(rest.substr(pos)));
                            }
                            break;
                        }
                        if (d2 == string::npos &&
                            (modules[target_mid]->func_slices.count(mem) ||
                             func_ids.count(modKey(target_mid, mem)))) {
                            int fid = ensureImportedFunc(target_mid, mem);
                            emit(OpCode::CONST_FUNC, fid);
                            break;
                        }
                        cout << "VM Compile Error: Symbol '" << mem << "' not found in module '" << prefix << "'\n";
                        has_error = true;
                        break;
                    }

                    // Normal struct field access (`obj.field`)
                    int slot = 0;
                    bool is_loc = resolveVar(prefix, slot, false);
                    emit(is_loc ? OpCode::LOAD_LOCAL : OpCode::LOAD_GLOBAL, slot);

                    size_t next_dot = dot;
                    while ((next_dot = vname.find('.', next_dot + 1)) != string::npos) {
                        string field = vname.substr(dot + 1, next_dot - dot - 1);
                        emit(OpCode::OBJ_GET, addString(field));
                        dot = next_dot;
                    }
                    emit(OpCode::OBJ_GET, addString(vname.substr(dot + 1)));
                    break;
                }

                string fkey = modKey(current_mod_id, vname);
                if (func_ids.count(fkey)) {
                    emit(OpCode::CONST_FUNC, func_ids[fkey]);
                    break;
                }
                if (current_mod_id != 0 && modules[current_mod_id]->func_slices.count(vname)) {
                    int fid = ensureImportedFunc(current_mod_id, vname);
                    emit(OpCode::CONST_FUNC, fid);
                    break;
                }

                int slot = 0;
                bool is_loc = resolveVar(vname, slot, false);
                emit(is_loc ? OpCode::LOAD_LOCAL : OpCode::LOAD_GLOBAL, slot);
                break;
            }
            case NodeType::ListLiteral: {
                auto lst = static_cast<ListLiteralNode*>(node);
                for (auto elem : lst->elements) compileExpr(elem);
                emit(OpCode::LIST_NEW, (int)lst->elements.size());
                break;
            }
            case NodeType::ListIndex: {
                auto idx_node = static_cast<ListIndexNode*>(node);
                int slot = 0;
                bool is_loc = false;
                size_t dot = idx_node->name.find('.');
                if (dot != string::npos) {
                    string pfx = idx_node->name.substr(0, dot);
                    string mem = idx_node->name.substr(dot + 1);
                    auto iit = modules[current_mod_id]->imports.find(pfx);
                    if (iit != modules[current_mod_id]->imports.end()) {
                        slot = ensureImportedGlobal(iit->second, mem);
                        is_loc = false;
                    } else {
                        is_loc = resolveVar(idx_node->name, slot, false);
                    }
                } else {
                    is_loc = resolveVar(idx_node->name, slot, false);
                }
                compileExpr(idx_node->index);
                emit(OpCode::LIST_GET, slot, is_loc ? 1 : 0);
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

    int compileCondJumpFalse(ASTNode* cond) {
        if (!in_function && cond && cond->type == NodeType::Binary) {
            auto bin = static_cast<BinaryNode*>(cond);
            if (bin->left && bin->left->type == NodeType::Variable) {
                const string& lname = static_cast<VariableNode*>(bin->left)->name;
                if (lname.find('.') == string::npos) {
                    int lslot = 0;
                    resolveVar(lname, lslot, false);

                    if (bin->right && bin->right->type == NodeType::Number) {
                        auto rnum = static_cast<NumberNode*>(bin->right);
                        double rv = rnum->value;
                        if (!rnum->is_float && rv == floor(rv)) {
                            if (bin->op == "<")  return emit(OpCode::JMP_NOT_LT_GI,  lslot, 0, 0, (long long)rv);
                            if (bin->op == "<=") return emit(OpCode::JMP_NOT_LTE_GI, lslot, 0, 0, (long long)rv);
                        }
                    }
                    if (bin->right && bin->right->type == NodeType::Variable) {
                        const string& rname = static_cast<VariableNode*>(bin->right)->name;
                        if (rname.find('.') == string::npos) {
                            int rslot = 0;
                            resolveVar(rname, rslot, false);
                            if (bin->op == "<")  return emit(OpCode::JMP_NOT_LT_GG,  lslot, 0, rslot);
                            if (bin->op == "<=") return emit(OpCode::JMP_NOT_LTE_GG, lslot, 0, rslot);
                        }
                    }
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
            auto rnum = static_cast<NumberNode*>(bin->right);
            double v = rnum->value;
            if (!rnum->is_float && v == floor(v)) {
                emit(dst_local ? OpCode::ADD_LOCAL_INT : OpCode::ADD_GLOBAL_INT,
                     dst_slot, 0, 0, sign * (long long)v);
                return true;
            }
        }
        if (bin->right && bin->right->type == NodeType::Unary) {
            auto u = static_cast<UnaryNode*>(bin->right);
            if (u->op == "-" && u->child && u->child->type == NodeType::Number) {
                auto rnum = static_cast<NumberNode*>(u->child);
                double v = rnum->value;
                if (!rnum->is_float && v == floor(v)) {
                    emit(dst_local ? OpCode::ADD_LOCAL_INT : OpCode::ADD_GLOBAL_INT,
                         dst_slot, 0, 0, -sign * (long long)v);
                    return true;
                }
            }
        }
        if (bin->op == "+" && bin->right && bin->right->type == NodeType::Variable) {
            string rname = static_cast<VariableNode*>(bin->right)->name;
            if (rname.find('.') != string::npos) return false;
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
            case NodeType::Using: {
                auto u = static_cast<UsingNode*>(stmt);
                string norm_lib = normalizeLibName(u->libName);
                if (norm_lib != "ioput" && norm_lib != "math" && norm_lib != "algo" && norm_lib != "gui") {
                    cout << "VM Compile Error: Unknown library '" << u->libName << "'\n";
                    has_error = true;
                    break;
                }
                modules[current_mod_id]->active_libs[norm_lib] = u->alias;
                if (!u->alias.empty()) {
                    modules[current_mod_id]->lib_aliases[u->alias] = norm_lib;
                }
                break;
            }

            case NodeType::Import: {
                auto imp = static_cast<ImportNode*>(stmt);
                int sub_mid = loadOrIndexModule(imp->path, modules[current_mod_id]->dir);
                if (sub_mid >= 0) modules[current_mod_id]->imports[imp->alias] = sub_mid;
                break;
            }

            case NodeType::Block: {
                auto blk = static_cast<BlockNode*>(stmt);
                for (auto s : blk->statements) compileStmt(s);
                break;
            }

            case NodeType::Declare: {
                auto decl = static_cast<DeclareNode*>(stmt);
                bool already_existed = in_function
                    ? (local_slots.count(decl->name) > 0)
                    : (global_slots.count(modKey(current_mod_id, decl->name)) > 0);
                compileExpr(decl->value);
                int slot = 0;
                bool is_loc = resolveVar(decl->name, slot, true);
                emit(is_loc ? OpCode::STORE_LOCAL : OpCode::STORE_GLOBAL, slot);

                // Lobster CTRC: If declared inside a loop body, register for deterministic end-of-iteration drop
                if (!already_existed && !loop_stack.empty()) {
                    auto& lvars = loop_stack.back().loop_vars;
                    bool found = false;
                    for (const auto& p : lvars) {
                        if (p.first == slot && p.second == is_loc) { found = true; break; }
                    }
                    if (!found) lvars.push_back({slot, is_loc});
                }
                break;
            }

            case NodeType::Assign: {
                auto asgn = static_cast<AssignNode*>(stmt);

                size_t dot = asgn->name.find('.');
                if (dot != string::npos) {
                    string prefix = asgn->name.substr(0, dot);
                    string rest   = asgn->name.substr(dot + 1);

                    // Imported module global or struct field assignment (`mod.x = 5`, `mod.obj.f = 5`)
                    auto iit = modules[current_mod_id]->imports.find(prefix);
                    if (iit != modules[current_mod_id]->imports.end()) {
                        int target_mid = iit->second;
                        size_t d2 = rest.find('.');
                        if (d2 == string::npos) {
                            int slot = ensureImportedGlobal(target_mid, rest);
                            if (slot < 0) return;
                            compileExpr(asgn->value);
                            emit(OpCode::STORE_GLOBAL, slot);
                            break;
                        } else {
                            int slot = ensureImportedGlobal(target_mid, rest.substr(0, d2));
                            if (slot < 0) return;
                            compileExpr(asgn->value);
                            emit(OpCode::LOAD_GLOBAL, slot);
                            size_t pos = d2 + 1, nd;
                            while ((nd = rest.find('.', pos)) != string::npos) {
                                emit(OpCode::OBJ_GET, addString(rest.substr(pos, nd - pos)));
                                pos = nd + 1;
                            }
                            emit(OpCode::OBJ_SET, addString(rest.substr(pos)));
                            break;
                        }
                    }

                    // Normal struct field assignment (`obj.field = val`)
                    int slot = 0;
                    bool is_loc = resolveVar(prefix, slot, false);
                    compileExpr(asgn->value);
                    emit(is_loc ? OpCode::LOAD_LOCAL : OpCode::LOAD_GLOBAL, slot);

                    size_t next_dot = dot;
                    while ((next_dot = asgn->name.find('.', next_dot + 1)) != string::npos) {
                        string field = asgn->name.substr(dot + 1, next_dot - dot - 1);
                        emit(OpCode::OBJ_GET, addString(field));
                        dot = next_dot;
                    }
                    emit(OpCode::OBJ_SET, addString(asgn->name.substr(dot + 1)));
                    break;
                }

                int slot = 0;
                bool is_loc = resolveVar(asgn->name, slot, false);
                if (has_error) return;
                if (tryEmitFusedAssign(slot, is_loc, asgn->name, asgn->value)) break;
                compileExpr(asgn->value);
                emit(is_loc ? OpCode::STORE_LOCAL : OpCode::STORE_GLOBAL, slot);
                break;
            }

            case NodeType::ListAssign: {
                auto la = static_cast<ListAssignNode*>(stmt);
                int slot = 0;
                bool is_loc = false;
                size_t dot = la->name.find('.');
                if (dot != string::npos) {
                    string pfx = la->name.substr(0, dot);
                    string mem = la->name.substr(dot + 1);
                    auto iit = modules[current_mod_id]->imports.find(pfx);
                    if (iit != modules[current_mod_id]->imports.end()) {
                        slot = ensureImportedGlobal(iit->second, mem);
                        is_loc = false;
                    } else {
                        is_loc = resolveVar(la->name, slot, false);
                    }
                } else {
                    is_loc = resolveVar(la->name, slot, false);
                }
                if (has_error) return;
                compileExpr(la->index);
                compileExpr(la->value);
                emit(OpCode::LIST_SET, slot, is_loc ? 1 : 0);
                break;
            }

            case NodeType::Output: {
                auto out = static_cast<OutputNode*>(stmt);
                for (size_t i = 0; i < out->exprs.size(); i++) {
                    compileExpr(out->exprs[i]);
                    bool is_last = (i + 1 == out->exprs.size());
                    emit(OpCode::PRINT, is_last ? 1 : 0);
                }
                break;
            }

            case NodeType::Input: {
                auto in = static_cast<InputNode*>(stmt);
                for (const string& vname : in->names) {
                    int slot = 0;
                    bool is_loc = false;
                    size_t dot = vname.find('.');
                    if (dot != string::npos) {
                        string pfx = vname.substr(0, dot);
                        string mem = vname.substr(dot + 1);
                        auto iit = modules[current_mod_id]->imports.find(pfx);
                        if (iit != modules[current_mod_id]->imports.end()) {
                            slot = ensureImportedGlobal(iit->second, mem);
                            is_loc = false;
                        } else {
                            is_loc = resolveVar(vname, slot, false);
                        }
                    } else {
                        is_loc = resolveVar(vname, slot, false);
                    }
                    emit(is_loc ? OpCode::INPUT_LOCAL : OpCode::INPUT_GLOBAL, slot);
                }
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
                int fid = func_ids[modKey(current_mod_id, fn->name)];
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
                emitLoopScopeCleanup();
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
                int step_target = (int)code.size();
                emitLoopScopeCleanup();
                LoopCtx ctx = loop_stack.back();
                loop_stack.pop_back();

                for (int c_idx : ctx.continue_jumps) code[c_idx].a = step_target;

                compileStmt(fn->step);

                Instruction& last_inst = code.back();
                Instruction& cond_inst = code[exit_jmp];

                if (last_inst.op == OpCode::ADD_GLOBAL_INT &&
                    cond_inst.op == OpCode::JMP_NOT_LT_GI &&
                    last_inst.a == cond_inst.a) {
                    int var_slot = last_inst.a;
                    int step_val = (int)last_inst.imm_i;
                    long long limit_val = cond_inst.imm_i;
                    code.pop_back();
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
                    emitLoopScopeCleanup();
                    int j = emit(OpCode::JMP);
                    loop_stack.back().break_jumps.push_back(j);
                }
                break;
            }

            case NodeType::Continue: {
                if (!loop_stack.empty()) {
                    emitLoopScopeCleanup();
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

    bool compileProgram(ProgramNode* root, const string& entry_file = "") {
        code.clear(); str_pool.clear(); funcs.clear();
        global_slots.clear(); local_slots.clear(); func_ids.clear();
        modules.clear(); path_to_mod_id.clear();
        pending_funcs.clear(); pending_globals.clear(); global_init_state.clear();
        loop_stack.clear();
        current_mod_id = 0; in_function = false; current_fn_captures_global = false;
        has_error = false;

        if (!root) return false;

        // Register main entry file as module 0
        namespace fs = std::filesystem;
        auto main_mod = make_unique<ModuleIndex>();
        main_mod->mod_id = 0;
        if (!entry_file.empty()) {
            fs::path ep(entry_file);
            error_code ec;
            fs::path canon = fs::weakly_canonical(ep, ec);
            main_mod->canonical_path = ec ? ep.lexically_normal().string() : canon.string();
            main_mod->dir = ep.parent_path().empty() ? "." : ep.parent_path().string();
            path_to_mod_id[main_mod->canonical_path] = 0;
        }
        main_mod->deps_prepared = true;
        modules.push_back(std::move(main_mod));

        // IP 0: Boot jump -> jumps to imported global init chain (or straight to IP 1 if none)
        int boot_jmp = emit(OpCode::JMP, 1);

        // Pass 1: Pre-register imports, usings, and functions in main
        for (auto stmt : root->statements) {
            if (!stmt) continue;
            if (stmt->type == NodeType::Import || stmt->type == NodeType::Using) {
                compileStmt(stmt);
                if (has_error) return false;
            } else if (stmt->type == NodeType::Function) {
                auto fn = static_cast<FunctionNode*>(stmt);
                int fid = (int)funcs.size();
                func_ids[modKey(0, fn->name)] = fid;
                funcs.push_back({fn->name, 0, (int)fn->params.size(), 0, fn->capture_global, fn->is_ref_param});
            }
        }

        // Pass 2: Compile main program (starts at IP 1)
        for (auto stmt : root->statements) {
            if (!stmt || stmt->type == NodeType::Import || stmt->type == NodeType::Using) continue;
            compileStmt(stmt);
            if (has_error) return false;
        }

        emit(OpCode::HALT);

        // Pass 3: Lazily compile ONLY the imported functions & globals actually touched
        int next_init_target = 1;

        while (!pending_funcs.empty() || !pending_globals.empty()) {
            while (!pending_funcs.empty()) {
                PendingFunc pf = pending_funcs.back();
                pending_funcs.pop_back();

                prepareModuleDeps(pf.mod_id);
                if (has_error) { delete pf.ast; return false; }

                current_mod_id = pf.mod_id;
                in_function = true;
                current_fn_captures_global = pf.ast->capture_global;
                local_slots.clear();

                funcs[pf.fid].entry_ip = (int)code.size();
                for (const string& p : pf.ast->params) getOrCreateLocal(p);
                compileStmt(pf.ast->body);
                emit(OpCode::RET, 0);

                funcs[pf.fid].local_count = (int)local_slots.size();
                in_function = false;
                current_fn_captures_global = false;
                delete pf.ast;
                if (has_error) return false;
            }

            if (!pending_globals.empty()) {
                vector<PendingGlobal> batch = std::move(pending_globals);
                pending_globals.clear();

                sort(batch.begin(), batch.end(), [](const PendingGlobal& x, const PendingGlobal& y) {
                    if (x.mod_id != y.mod_id) return x.mod_id < y.mod_id;
                    return x.start_tok < y.start_tok;
                });

                int batch_entry = (int)code.size();
                for (const auto& pg : batch) {
                    emitGlobalInitRecursive(pg.mod_id, pg.name);
                    if (has_error) return false;
                }

                if ((int)code.size() > batch_entry) {
                    emit(OpCode::JMP, next_init_target);
                    next_init_target = batch_entry;
                }
            }
        }

        code[boot_jmp].a = next_init_target;
        current_mod_id = 0;
        num_globals = (int)global_slots.size();
        return !has_error;
    }
};

//=====================================================
// 4. DIRECT-THREADED AGADO VM (With Lobster CTRC + Flat-Array ARC)
//=====================================================
class BytecodeVM {
    struct RefBinding { int param_idx; AgdVal* target_ptr; };
    struct CallFrame  { int return_ip; int caller_bp; int func_id; int ref_start; int ref_count; bool keep_return; };

    struct ObjectShape {
        unordered_map<int, int> prop_offsets;
        unordered_map<int, int> transitions;
    };

    struct AgdObject {
        int shape_id;
        vector<AgdVal> fields;
    };

    struct AgdPQ {
        bool is_min = false;
        vector<AgdVal> heap;
    };

    struct AgdMapKey {
        uint8_t kind = 0; // 0 = int/bool, 1 = double, 2 = string
        long long i_val = 0;
        double d_val = 0.0;
        string s_val = "";

        bool operator<(const AgdMapKey& o) const {
            if (kind != o.kind) return kind < o.kind;
            if (kind == 0) return i_val < o.i_val;
            if (kind == 1) return d_val < o.d_val;
            return s_val < o.s_val;
        }
    };

    struct AgdMap {
        map<AgdMapKey, pair<AgdVal, AgdVal>> entries;
    };

    static AgdMapKey makeMapKey(const AgdVal& k, const vector<string>& strs) {
        AgdMapKey mk;
        if (k.type == ValType::STRING) {
            mk.kind = 2;
            mk.s_val = strs[k.str_id];
        } else if (k.type == ValType::DOUBLE) {
            mk.kind = 1;
            mk.d_val = k.d;
        } else {
            mk.kind = 0;
            mk.i_val = (long long)k.asNum();
        }
        return mk;
    }

    static bool agdValLess(const AgdVal& a, const AgdVal& b, const vector<string>& strs, const vector<vector<AgdVal>>& lists) {
        if (a.type == ValType::STRING && b.type == ValType::STRING)
            return strs[a.str_id] < strs[b.str_id];
        if (a.type == ValType::LIST && b.type == ValType::LIST) {
            const auto& va = lists[a.list_id];
            const auto& vb = lists[b.list_id];
            size_t n = std::min(va.size(), vb.size());
            for (size_t i = 0; i < n; i++) {
                if (agdValLess(va[i], vb[i], strs, lists)) return true;
                if (agdValLess(vb[i], va[i], strs, lists)) return false;
            }
            return va.size() < vb.size();
        }
        return a.asNum() < b.asNum();
    }

    void printVal(const AgdVal& v, const vector<string>& strs, const FuncProto* funcs) const {
        if (v.type == ValType::INT) cout << v.i;
        else if (v.type == ValType::DOUBLE) cout << v.d;
        else if (v.type == ValType::BOOL) cout << (v.b ? "true" : "false");
        else if (v.type == ValType::STRING) cout << strs[v.str_id];
        else if (v.type == ValType::OBJECT) cout << "<struct:" << v.obj_id << ">";
        else if (v.type == ValType::FUNCTION) cout << "<function:" << funcs[v.func_id].name << ">";
        else if (v.type == ValType::LIST) {
            const auto& vec = list_pool[v.list_id];
            cout << "[";
            for (size_t i = 0; i < vec.size(); i++) {
                if (i > 0) cout << ", ";
                printVal(vec[i], strs, funcs);
            }
            cout << "]";
        }
        else if (v.type == ValType::STACK) {
            const auto& st = stack_pool[v.stack_id];
            cout << "stack[";
            for (size_t i = 0; i < st.size(); i++) {
                if (i > 0) cout << ", ";
                printVal(st[i], strs, funcs);
            }
            cout << "]";
        }
        else if (v.type == ValType::PQ) {
            const auto& pq = pq_pool[v.pq_id];
            cout << (pq.is_min ? "min_pq[" : "pq[");
            for (size_t i = 0; i < pq.heap.size(); i++) {
                if (i > 0) cout << ", ";
                printVal(pq.heap[i], strs, funcs);
            }
            cout << "]";
        }
        else if (v.type == ValType::MAP) {
            const auto& mp = map_pool[v.map_id];
            cout << "{";
            size_t idx = 0;
            for (const auto& kv : mp.entries) {
                if (idx++ > 0) cout << ", ";
                printVal(kv.second.first, strs, funcs);
                cout << ": ";
                printVal(kv.second.second, strs, funcs);
            }
            cout << "}";
        }
    }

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

    static void readInputValue(AgdVal& target, vector<string>& strs) {
        if (target.type == ValType::STRING) {
            string s; cin >> ws; getline(cin, s);
            strs.push_back(s); target = AgdVal::fromStr((int)strs.size() - 1); return;
        }
        if (target.type == ValType::DOUBLE) { double x = 0.0; cin >> x; target = AgdVal::fromDouble(x); return; }
        if (target.type == ValType::BOOL) {
            string raw; cin >> raw;
            target = AgdVal::fromBool(raw == "true" || raw == "True" || raw == "TRUE" || raw == "1"); return;
        }

        string raw; if (!(cin >> raw)) return;
        if (raw == "true" || raw == "True" || raw == "TRUE") { target = AgdVal::fromBool(true); return; }
        if (raw == "false" || raw == "False" || raw == "FALSE") { target = AgdVal::fromBool(false); return; }

        bool is_num = true, has_dot = false;
        size_t start = (raw[0] == '-' || raw[0] == '+') ? 1 : 0;
        if (start == raw.size()) is_num = false;
        for (size_t i = start; i < raw.size(); i++) {
            if (raw[i] == '.') {
                if (has_dot) is_num = false; has_dot = true;
            } else if (!isdigit(static_cast<unsigned char>(raw[i]))) { is_num = false; }
        }

        if (is_num) {
            if (has_dot) target = AgdVal::fromDouble(stod(raw));
            else target = AgdVal::fromInt(stoll(raw));
            return;
        }

        if (raw.front() == '"' && (raw.size() == 1 || raw.back() != '"')) {
            string rest; getline(cin, rest, '"'); raw = raw.substr(1) + rest;
        } else if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') {
            raw = raw.substr(1, raw.size() - 2);
        }
        strs.push_back(raw); target = AgdVal::fromStr((int)strs.size() - 1);
    }

public:
    vector<AgdVal> globals_buf;
    vector<AgdVal> locals_buf;
    vector<AgdVal> stack_buf;
    vector<CallFrame> call_stack_buf;
    vector<RefBinding> ref_stack;

    // Flat-Array Memory Pools
    vector<vector<AgdVal>> list_pool;
    vector<vector<AgdVal>> stack_pool;
    vector<AgdPQ> pq_pool;
    vector<AgdMap> map_pool;
    vector<AgdObject> obj_pool;
    vector<ObjectShape> shape_pool;

    // Flat-Array ARC Reference Counts & Free-List Stacks
    vector<int> list_ref, list_free;
    vector<int> stack_ref, stack_free;
    vector<int> pq_ref, pq_free;
    vector<int> map_ref, map_free;
    vector<int> obj_ref, obj_free;

    BytecodeVM() : globals_buf(256), locals_buf(65536), stack_buf(512), call_stack_buf(512) {
        ios::sync_with_stdio(false);
        ref_stack.reserve(128);
        list_pool.reserve(64);  list_ref.reserve(64);  list_free.reserve(64);
        stack_pool.reserve(32); stack_ref.reserve(32); stack_free.reserve(32);
        pq_pool.reserve(32);    pq_ref.reserve(32);    pq_free.reserve(32);
        map_pool.reserve(32);   map_ref.reserve(32);   map_free.reserve(32);
        obj_pool.reserve(1024); obj_ref.reserve(1024); obj_free.reserve(1024);
        shape_pool.reserve(128);
    }

    //=====================================================
    // LOBSTER CTRC + O(1) FREE-LIST MEMORY OPERATIONS
    //=====================================================
    inline int alloc_list() {
        if (!list_free.empty()) {
            int id = list_free.back();
            list_free.pop_back();
            list_ref[id] = 1;
            return id;
        }
        list_pool.emplace_back();
        list_ref.push_back(1);
        return (int)list_pool.size() - 1;
    }

    inline int alloc_stack() {
        if (!stack_free.empty()) {
            int id = stack_free.back();
            stack_free.pop_back();
            stack_ref[id] = 1;
            return id;
        }
        stack_pool.emplace_back();
        stack_ref.push_back(1);
        return (int)stack_pool.size() - 1;
    }

    inline int alloc_pq() {
        if (!pq_free.empty()) {
            int id = pq_free.back();
            pq_free.pop_back();
            pq_pool[id].is_min = false;
            pq_ref[id] = 1;
            return id;
        }
        pq_pool.push_back({});
        pq_ref.push_back(1);
        return (int)pq_pool.size() - 1;
    }

    inline int alloc_map() {
        if (!map_free.empty()) {
            int id = map_free.back();
            map_free.pop_back();
            map_ref[id] = 1;
            return id;
        }
        map_pool.push_back({});
        map_ref.push_back(1);
        return (int)map_pool.size() - 1;
    }

    inline int alloc_obj() {
        if (!obj_free.empty()) {
            int id = obj_free.back();
            obj_free.pop_back();
            obj_pool[id].shape_id = 0;
            obj_ref[id] = 1;
            return id;
        }
        obj_pool.push_back({0, {}});
        obj_ref.push_back(1);
        return (int)obj_pool.size() - 1;
    }

    inline void inc_ref(const AgdVal& v) {
        switch (v.type) {
            case ValType::LIST:   list_ref[v.list_id]++; break;
            case ValType::OBJECT: obj_ref[v.obj_id]++; break;
            case ValType::STACK:  stack_ref[v.stack_id]++; break;
            case ValType::PQ:     pq_ref[v.pq_id]++; break;
            case ValType::MAP:    map_ref[v.map_id]++; break;
            default: break;
        }
    }

    void dec_ref(const AgdVal& v) {
        switch (v.type) {
            case ValType::LIST: {
                int id = v.list_id;
                if (id >= 0 && id < (int)list_ref.size() && list_ref[id] > 0) {
                    if (--list_ref[id] == 0) {
                        for (const auto& item : list_pool[id]) dec_ref(item);
                        list_pool[id].clear(); // Keeps vector capacity warm in L1 cache!
                        list_free.push_back(id);
                    }
                }
                break;
            }
            case ValType::OBJECT: {
                int id = v.obj_id;
                if (id >= 0 && id < (int)obj_ref.size() && obj_ref[id] > 0) {
                    if (--obj_ref[id] == 0) {
                        for (const auto& field : obj_pool[id].fields) dec_ref(field);
                        obj_pool[id].fields.clear();
                        obj_pool[id].shape_id = 0;
                        obj_free.push_back(id);
                    }
                }
                break;
            }
            case ValType::STACK: {
                int id = v.stack_id;
                if (id >= 0 && id < (int)stack_ref.size() && stack_ref[id] > 0) {
                    if (--stack_ref[id] == 0) {
                        for (const auto& item : stack_pool[id]) dec_ref(item);
                        stack_pool[id].clear();
                        stack_free.push_back(id);
                    }
                }
                break;
            }
            case ValType::PQ: {
                int id = v.pq_id;
                if (id >= 0 && id < (int)pq_ref.size() && pq_ref[id] > 0) {
                    if (--pq_ref[id] == 0) {
                        for (const auto& item : pq_pool[id].heap) dec_ref(item);
                        pq_pool[id].heap.clear();
                        pq_free.push_back(id);
                    }
                }
                break;
            }
            case ValType::MAP: {
                int id = v.map_id;
                if (id >= 0 && id < (int)map_ref.size() && map_ref[id] > 0) {
                    if (--map_ref[id] == 0) {
                        for (const auto& kv : map_pool[id].entries) {
                            dec_ref(kv.second.first);
                            dec_ref(kv.second.second);
                        }
                        map_pool[id].entries.clear();
                        map_free.push_back(id);
                    }
                }
                break;
            }
            default: break;
        }
    }

    // Lobster Ownership Transfer:
    // - If `v.is_owned` is true (fresh allocation), moves ownership in O(1) with ZERO inc_ref!
    // - If `v.is_owned` is false (borrowed variable), increments ref_count so the destination shares ownership.
    inline AgdVal take_ownership(AgdVal v) {
        if (v.is_owned) {
            v.is_owned = false;
            return v;
        }
        inc_ref(v);
        return v;
    }

    // Lobster Borrow Release:
    // - If `v.is_owned` is true (unassigned temporary expression), immediately frees it.
    // - If `v.is_owned` is false (borrowed variable), does NOTHING (zero runtime overhead!).
    inline void release_temp(const AgdVal& v) {
        if (v.is_owned) {
            dec_ref(v);
        }
    }

    void execute(const BytecodeCompiler& module) {
        if ((int)globals_buf.size() < module.num_globals + 16) {
            globals_buf.resize(module.num_globals + 16);
        }
        list_pool.clear();  list_ref.clear();  list_free.clear();
        stack_pool.clear(); stack_ref.clear(); stack_free.clear();
        pq_pool.clear();    pq_ref.clear();    pq_free.clear();
        map_pool.clear();   map_ref.clear();   map_free.clear();
        obj_pool.clear();   obj_ref.clear();   obj_free.clear();

        shape_pool.clear();
        shape_pool.push_back({});

        const Instruction* __restrict prog = module.code.data();
        const FuncProto* __restrict funcs  = module.funcs.data();
        AgdVal* __restrict globals         = globals_buf.data();
        AgdVal* __restrict locals          = locals_buf.data();
        AgdVal* __restrict stack           = stack_buf.data();
        CallFrame* __restrict call_stack   = call_stack_buf.data();
        vector<string> strs                = module.str_pool;

        int ip = 0, sp = 0, bp = 0, fp = 0, pending_ref_start = 0;

        AgdGuiEngine gui;

        static const void* dispatch_table[] = {
            &&L_CONST_INT, &&L_CONST_DBL, &&L_CONST_BOOL, &&L_CONST_STR,
            &&L_LOAD_GLOBAL, &&L_STORE_GLOBAL, &&L_LOAD_LOCAL, &&L_STORE_LOCAL,
            &&L_FREE_GLOBAL, &&L_FREE_LOCAL,
            &&L_ADD_GLOBAL_INT, &&L_ADD_GLOBAL_GLOBAL, &&L_ADD_LOCAL_INT, &&L_ADD_LOCAL_LOCAL,
            &&L_JMP_NOT_LT_GI, &&L_JMP_NOT_LTE_GI, &&L_JMP_NOT_LT_GG, &&L_JMP_NOT_LTE_GG,
            &&L_FOR_STEP_LT_GI, &&L_FOR_STEP_LT_GG,
            &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH,
            &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH, &&L_MATH,
            &&L_NEG, &&L_NOT,
            &&L_JMP, &&L_JMP_FALSE,
            &&L_BIND_REF, &&L_CALL, &&L_RET, &&L_MATH_NATIVE, &&L_ALGO_NATIVE, &&L_GUI_NATIVE,
            &&L_PRINT, &&L_INPUT_GLOBAL, &&L_INPUT_LOCAL,
            &&L_LIST_NEW, &&L_LIST_GET, &&L_LIST_SET, &&L_LIST_METHOD,
            &&L_OBJ_NEW, &&L_OBJ_GET, &&L_OBJ_SET, &&L_OBJ_CALL, &&L_CONST_FUNC,
            &&L_HALT
        };

        const Instruction* inst;
        #define DISPATCH() do { inst = &prog[ip++]; goto *dispatch_table[(uint8_t)inst->op]; } while(0)

        DISPATCH();

        L_CONST_INT:  stack[sp++] = AgdVal::fromInt(inst->imm_i, inst->a != 0); DISPATCH();
        L_CONST_DBL:  stack[sp++] = AgdVal::fromDouble(inst->imm_d); DISPATCH();
        L_CONST_BOOL: stack[sp++] = AgdVal::fromBool(inst->a != 0); DISPATCH();
        L_CONST_STR:  stack[sp++] = AgdVal::fromStr(inst->a); DISPATCH();

        // Lobster Borrow Load: Pushes variable with `is_owned = false` (Zero inc_ref!)
        L_LOAD_GLOBAL:  stack[sp++] = globals[inst->a]; DISPATCH();
        L_LOAD_LOCAL:   stack[sp++] = locals[bp + inst->a]; DISPATCH();

        // Lobster Move/Share Store: Transfers ownership of fresh allocations or increments shared variable refs
        L_STORE_GLOBAL: {
            AgdVal nv = take_ownership(stack[--sp]);
            AgdVal ov = globals[inst->a];
            globals[inst->a] = nv;
            dec_ref(ov);
            DISPATCH();
        }
        L_STORE_LOCAL: {
            AgdVal nv = take_ownership(stack[--sp]);
            AgdVal ov = locals[bp + inst->a];
            locals[bp + inst->a] = nv;
            dec_ref(ov);
            DISPATCH();
        }

        // Lobster Scope Exit Drop: Deterministically recycles loop-local variables at the end of each iteration
        L_FREE_GLOBAL: {
            dec_ref(globals[inst->a]);
            globals[inst->a] = AgdVal::fromInt(0);
            DISPATCH();
        }
        L_FREE_LOCAL: {
            dec_ref(locals[bp + inst->a]);
            locals[bp + inst->a] = AgdVal::fromInt(0);
            DISPATCH();
        }

        L_ADD_GLOBAL_INT:
            if (globals[inst->a].type == ValType::INT) globals[inst->a].i += inst->imm_i;
            else globals[inst->a].d += (double)inst->imm_i;
            DISPATCH();

        L_ADD_GLOBAL_GLOBAL:
            if (globals[inst->a].type == ValType::INT && globals[inst->b].type == ValType::INT)
                globals[inst->a].i += globals[inst->b].i;
            else
                globals[inst->a] = AgdVal::fromDouble(globals[inst->a].asNum() + globals[inst->b].asNum());
            DISPATCH();

        L_ADD_LOCAL_INT:
            if (locals[bp + inst->a].type == ValType::INT) locals[bp + inst->a].i += inst->imm_i;
            else locals[bp + inst->a].d += (double)inst->imm_i;
            DISPATCH();

        L_ADD_LOCAL_LOCAL:
            if (locals[bp + inst->a].type == ValType::INT && locals[bp + inst->b].type == ValType::INT)
                locals[bp + inst->a].i += locals[bp + inst->b].i;
            else
                locals[bp + inst->a] = AgdVal::fromDouble(locals[bp + inst->a].asNum() + locals[bp + inst->b].asNum());
            DISPATCH();

        L_JMP_NOT_LT_GI:  if (globals[inst->a].i >= inst->imm_i) ip = inst->b; DISPATCH();
        L_JMP_NOT_LTE_GI: if (globals[inst->a].i > inst->imm_i) ip = inst->b; DISPATCH();
        L_JMP_NOT_LT_GG:  if (globals[inst->a].i >= globals[inst->c].i) ip = inst->b; DISPATCH();
        L_JMP_NOT_LTE_GG: if (globals[inst->a].i > globals[inst->c].i) ip = inst->b; DISPATCH();

        L_FOR_STEP_LT_GI: if ((globals[inst->a].i += inst->c) < inst->imm_i) ip = inst->b; DISPATCH();
        L_FOR_STEP_LT_GG: if ((globals[inst->a].i += inst->c) < globals[inst->b].i) ip = (int)inst->imm_i; DISPATCH();

        L_MATH: {
            AgdVal R = stack[--sp];
            AgdVal L = stack[--sp];
            stack[sp++] = mathOp(L, R, inst->op, strs);
            release_temp(R);
            release_temp(L);
            DISPATCH();
        }

        L_NEG:
            if (stack[sp - 1].type == ValType::INT) stack[sp - 1].i = -stack[sp - 1].i;
            else stack[sp - 1].d = -stack[sp - 1].asNum();
            DISPATCH();

        L_NOT: {
            AgdVal v = stack[sp - 1];
            stack[sp - 1] = AgdVal::fromBool(!v.isTruthy());
            release_temp(v);
            DISPATCH();
        }

        L_JMP: ip = inst->a; DISPATCH();
        L_JMP_FALSE: {
            AgdVal cond = stack[--sp];
            if (!cond.isTruthy()) ip = inst->a;
            release_temp(cond);
            DISPATCH();
        }

        L_BIND_REF: {
            AgdVal* target = (inst->c == 1) ? &locals[bp + inst->b] : &globals[inst->b];
            ref_stack.push_back({inst->a, target});
            DISPATCH();
        }

        L_CALL: {
            int fid = inst->a;
            const FuncProto& fn = funcs[fid];
            int argc = inst->b;
            bool keep_ret = (inst->c == 1);
            int ref_cnt = (int)ref_stack.size() - pending_ref_start;
            int new_bp = (fp == 0) ? 0 : (bp + funcs[call_stack[fp - 1].func_id].local_count);

            for (int i = argc - 1; i >= 0; i--) {
                AgdVal arg_val = stack[--sp];
                if (i < fn.param_count) {
                    AgdVal old_loc = locals[new_bp + i];
                    locals[new_bp + i] = take_ownership(arg_val);
                    dec_ref(old_loc);
                } else {
                    release_temp(arg_val);
                }
            }

            call_stack[fp++] = {ip, bp, fid, pending_ref_start, ref_cnt, keep_ret};
            pending_ref_start = (int)ref_stack.size();
            bp = new_bp;
            ip = fn.entry_ip;
            DISPATCH();
        }

        L_RET: {
            AgdVal ret_val = (inst->a == 1) ? stack[--sp] : AgdVal::fromInt(0);
            if (fp == 0) {
                gui.close();
                return;
            }

            const CallFrame& frame = call_stack[--fp];

            // 1. Write back reference parameters (&b) with proper ARC ownership
            for (int i = 0; i < frame.ref_count; i++) {
                const RefBinding& rb = ref_stack[frame.ref_start + i];
                AgdVal updated = locals[bp + rb.param_idx];
                inc_ref(updated);
                dec_ref(*(rb.target_ptr));
                *(rb.target_ptr) = updated;
            }
            ref_stack.resize(frame.ref_start);
            pending_ref_start = frame.ref_start;

            // 2. Secure return value ownership BEFORE dropping function local variables
            if (frame.keep_return) {
                if (ret_val.isHeapType() && !ret_val.is_owned) {
                    inc_ref(ret_val);
                    ret_val.is_owned = true;
                }
            } else {
                release_temp(ret_val);
            }

            // 3. Deterministic Function Scope Cleanup: drop all locals owned by this frame
            int l_cnt = funcs[frame.func_id].local_count;
            for (int i = 0; i < l_cnt; i++) {
                dec_ref(locals[bp + i]);
                locals[bp + i] = AgdVal::fromInt(0);
            }

            bp = frame.caller_bp;
            ip = frame.return_ip;
            if (frame.keep_return) stack[sp++] = ret_val;
            DISPATCH();
        }

        L_MATH_NATIVE: {
            int math_id = inst->a, argc = inst->b;
            bool keep = (inst->c == 1);
            double res = 0.0;
            if (math_id == 1) {
                for (int i = 0; i < argc; i++) { AgdVal v = stack[--sp]; res += v.asNum(); release_temp(v); }
            } else if (math_id == 2) {
                double sub_sum = 0;
                for (int i = 0; i < argc - 1; i++) { AgdVal v = stack[--sp]; sub_sum += v.asNum(); release_temp(v); }
                AgdVal first = stack[--sp];
                res = first.asNum() - sub_sum;
                release_temp(first);
            } else if (math_id == 3) {
                res = 1.0;
                for (int i = 0; i < argc; i++) { AgdVal v = stack[--sp]; res *= v.asNum(); release_temp(v); }
            } else if (math_id == 4) {
                AgdVal denom_v = stack[--sp], num_v = stack[--sp];
                double denom = denom_v.asNum(), num = num_v.asNum();
                res = (denom != 0.0) ? (num / denom) : 0.0;
                release_temp(denom_v); release_temp(num_v);
            } else {
                AgdVal xv = (argc > 0) ? stack[--sp] : AgdVal::fromInt(0);
                double x = xv.asNum();
                if (math_id == 5) res = x * x;
                else if (math_id == 6) res = (x >= 0) ? sqrt(x) : 0.0;
                else if (math_id == 7) res = abs(x);
                else if (math_id == 8) res = floor(x + 0.5);
                else if (math_id == 9) res = ceil(x);
                else if (math_id == 10) res = floor(x);
                if (argc > 0) release_temp(xv);
            }
            if (keep) {
                if (res == floor(res) && abs(res) < 9e15) stack[sp++] = AgdVal::fromInt((long long)res);
                else stack[sp++] = AgdVal::fromDouble(res);
            }
            DISPATCH();
        }

        // =====================================================
        // ALGORITHUM NATIVE FUNCTIONS (`alias.stack()`, `alias.sort()`, etc.)
        // =====================================================
        L_ALGO_NATIVE: {
            int algo_id = inst->a, argc = inst->b;
            bool keep = (inst->c == 1);
            int arg_base = sp - argc;
            sp = arg_base;

            AgdVal ret = AgdVal::fromInt(0);

            auto less_fn = [&](const AgdVal& a, const AgdVal& b) {
                return agdValLess(a, b, strs, list_pool);
            };
            auto greater_fn = [&](const AgdVal& a, const AgdVal& b) {
                return agdValLess(b, a, strs, list_pool);
            };

            switch (algo_id) {
                // 1: max(...) or max(list)
                case 1: {
                    if (argc == 1 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        if (!vec.empty()) {
                            ret = vec[0];
                            for (size_t i = 1; i < vec.size(); i++)
                                if (less_fn(ret, vec[i])) ret = vec[i];
                            if (keep && stack[arg_base].is_owned && ret.isHeapType()) {
                                inc_ref(ret);
                                ret.is_owned = true;
                            }
                        }
                    } else if (argc > 0) {
                        int best_idx = 0;
                        ret = stack[arg_base];
                        for (int i = 1; i < argc; i++) {
                            if (less_fn(ret, stack[arg_base + i])) {
                                ret = stack[arg_base + i];
                                best_idx = i;
                            }
                        }
                        if (keep && stack[arg_base + best_idx].is_owned) {
                            stack[arg_base + best_idx] = AgdVal::fromInt(0);
                        }
                    }
                    break;
                }
                // 2: min(...) or min(list)
                case 2: {
                    if (argc == 1 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        if (!vec.empty()) {
                            ret = vec[0];
                            for (size_t i = 1; i < vec.size(); i++)
                                if (less_fn(vec[i], ret)) ret = vec[i];
                            if (keep && stack[arg_base].is_owned && ret.isHeapType()) {
                                inc_ref(ret);
                                ret.is_owned = true;
                            }
                        }
                    } else if (argc > 0) {
                        int best_idx = 0;
                        ret = stack[arg_base];
                        for (int i = 1; i < argc; i++) {
                            if (less_fn(stack[arg_base + i], ret)) {
                                ret = stack[arg_base + i];
                                best_idx = i;
                            }
                        }
                        if (keep && stack[arg_base + best_idx].is_owned) {
                            stack[arg_base + best_idx] = AgdVal::fromInt(0);
                        }
                    }
                    break;
                }
                // 3: gcd(a, b)
                case 3: {
                    if (argc >= 2) {
                        long long a = (long long)stack[arg_base].asNum();
                        long long b = (long long)stack[arg_base + 1].asNum();
                        ret = AgdVal::fromInt(std::gcd(a, b));
                    }
                    break;
                }
                // 4: lcm(a, b)
                case 4: {
                    if (argc >= 2) {
                        long long a = (long long)stack[arg_base].asNum();
                        long long b = (long long)stack[arg_base + 1].asNum();
                        ret = AgdVal::fromInt(std::lcm(a, b));
                    }
                    break;
                }
                // 5: list(e1, e2, ...)
                case 5: {
                    int id = alloc_list();
                    auto& vec = list_pool[id];
                    vec.resize(argc);
                    for (int i = 0; i < argc; i++) {
                        vec[i] = take_ownership(stack[arg_base + i]);
                        stack[arg_base + i] = AgdVal::fromInt(0);
                    }
                    ret = AgdVal::fromList(id, true);
                    break;
                }
                // 6: stack(e1, e2, ...)
                case 6: {
                    int id = alloc_stack();
                    auto& st = stack_pool[id];
                    st.resize(argc);
                    for (int i = 0; i < argc; i++) {
                        st[i] = take_ownership(stack[arg_base + i]);
                        stack[arg_base + i] = AgdVal::fromInt(0);
                    }
                    ret = AgdVal::fromStack(id, true);
                    break;
                }
                // 7: pq(...) / max_pq(...)
                case 7: {
                    int id = alloc_pq();
                    auto& pq = pq_pool[id];
                    pq.is_min = false;
                    int start_idx = 0;
                    if (argc >= 1 && stack[arg_base].type == ValType::STRING &&
                        (strs[stack[arg_base].str_id] == "min" || strs[stack[arg_base].str_id] == "MIN")) {
                        pq.is_min = true;
                        start_idx = 1;
                    }
                    for (int i = start_idx; i < argc; i++) {
                        pq.heap.push_back(take_ownership(stack[arg_base + i]));
                        stack[arg_base + i] = AgdVal::fromInt(0);
                        if (pq.is_min) std::push_heap(pq.heap.begin(), pq.heap.end(), greater_fn);
                        else std::push_heap(pq.heap.begin(), pq.heap.end(), less_fn);
                    }
                    ret = AgdVal::fromPQ(id, true);
                    break;
                }
                // 8: min_pq(...)
                case 8: {
                    int id = alloc_pq();
                    auto& pq = pq_pool[id];
                    pq.is_min = true;
                    for (int i = 0; i < argc; i++) {
                        pq.heap.push_back(take_ownership(stack[arg_base + i]));
                        stack[arg_base + i] = AgdVal::fromInt(0);
                        std::push_heap(pq.heap.begin(), pq.heap.end(), greater_fn);
                    }
                    ret = AgdVal::fromPQ(id, true);
                    break;
                }
                // 9: map() / dict()
                case 9: {
                    int id = alloc_map();
                    ret = AgdVal::fromMap(id, true);
                    break;
                }
                // 10: sort(list, [desc])
                case 10: {
                    if (argc >= 1 && stack[arg_base].type == ValType::LIST) {
                        int lid = stack[arg_base].list_id;
                        bool desc = false;
                        if (argc >= 2) {
                            const AgdVal& opt = stack[arg_base + 1];
                            if (opt.type == ValType::STRING && (strs[opt.str_id] == "desc" || strs[opt.str_id] == "DESC"))
                                desc = true;
                            else if (opt.asNum() < 0)
                                desc = true;
                        }
                        if (desc) std::sort(list_pool[lid].begin(), list_pool[lid].end(), greater_fn);
                        else std::sort(list_pool[lid].begin(), list_pool[lid].end(), less_fn);
                        ret = stack[arg_base];
                        if (keep && stack[arg_base].is_owned) stack[arg_base] = AgdVal::fromInt(0);
                    }
                    break;
                }
                // 11: sort_desc(list)
                case 11: {
                    if (argc >= 1 && stack[arg_base].type == ValType::LIST) {
                        int lid = stack[arg_base].list_id;
                        std::sort(list_pool[lid].begin(), list_pool[lid].end(), greater_fn);
                        ret = stack[arg_base];
                        if (keep && stack[arg_base].is_owned) stack[arg_base] = AgdVal::fromInt(0);
                    }
                    break;
                }
                // 12: reverse(list)
                case 12: {
                    if (argc >= 1 && stack[arg_base].type == ValType::LIST) {
                        int lid = stack[arg_base].list_id;
                        std::reverse(list_pool[lid].begin(), list_pool[lid].end());
                        ret = stack[arg_base];
                        if (keep && stack[arg_base].is_owned) stack[arg_base] = AgdVal::fromInt(0);
                    }
                    break;
                }
                // 13: binary_search(list, target)
                case 13: {
                    if (argc >= 2 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        bool found = std::binary_search(vec.begin(), vec.end(), stack[arg_base + 1], less_fn);
                        ret = AgdVal::fromBool(found);
                    }
                    break;
                }
                // 14: lower_bound(list, target)
                case 14: {
                    if (argc >= 2 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        auto it = std::lower_bound(vec.begin(), vec.end(), stack[arg_base + 1], less_fn);
                        ret = AgdVal::fromInt((long long)(it - vec.begin()));
                    }
                    break;
                }
                // 15: upper_bound(list, target)
                case 15: {
                    if (argc >= 2 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        auto it = std::upper_bound(vec.begin(), vec.end(), stack[arg_base + 1], less_fn);
                        ret = AgdVal::fromInt((long long)(it - vec.begin()));
                    }
                    break;
                }
                // 16: sum(list)
                case 16: {
                    if (argc >= 1 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        double total = 0.0;
                        bool any_dbl = false;
                        for (const auto& item : vec) {
                            if (item.type == ValType::DOUBLE) any_dbl = true;
                            total += item.asNum();
                        }
                        if (!any_dbl && total == floor(total)) ret = AgdVal::fromInt((long long)total);
                        else ret = AgdVal::fromDouble(total);
                    }
                    break;
                }
                // 17: count(list, target)
                case 17: {
                    if (argc >= 2 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        AgdVal tgt = stack[arg_base + 1];
                        long long cnt = 0;
                        for (const auto& item : vec) if (item.equals(tgt, strs)) cnt++;
                        ret = AgdVal::fromInt(cnt);
                    }
                    break;
                }
                // 18: find(list, target)
                case 18: {
                    if (argc >= 2 && stack[arg_base].type == ValType::LIST) {
                        const auto& vec = list_pool[stack[arg_base].list_id];
                        AgdVal tgt = stack[arg_base + 1];
                        long long pos = -1;
                        for (size_t i = 0; i < vec.size(); i++) {
                            if (vec[i].equals(tgt, strs)) { pos = (long long)i; break; }
                        }
                        ret = AgdVal::fromInt(pos);
                    }
                    break;
                }
                // 19: swap(list, i, j)
                case 19: {
                    if (argc >= 3 && stack[arg_base].type == ValType::LIST) {
                        auto& vec = list_pool[stack[arg_base].list_id];
                        long long i = (long long)stack[arg_base + 1].asNum();
                        long long j = (long long)stack[arg_base + 2].asNum();
                        if (i >= 0 && i < (long long)vec.size() && j >= 0 && j < (long long)vec.size()) {
                            std::swap(vec[i], vec[j]);
                        }
                        ret = stack[arg_base];
                        if (keep && stack[arg_base].is_owned) stack[arg_base] = AgdVal::fromInt(0);
                    }
                    break;
                }
            }

            for (int i = 0; i < argc; i++) release_temp(stack[arg_base + i]);
            if (keep) stack[sp++] = ret;
            else release_temp(ret);
            DISPATCH();
        }

        // =====================================================
        // GUI NATIVE FUNCTIONS (`using: gui as g;`)
        // =====================================================
        L_GUI_NATIVE: {
            int gui_id = inst->a, argc = inst->b;
            bool keep = (inst->c == 1);
            int arg_base = sp - argc;
            sp = arg_base;

            auto gi = [&](int idx, int def = 0) -> int {
                return (idx < argc) ? (int)stack[arg_base + idx].asNum() : def;
            };
            auto gs = [&](int idx) -> string {
                if (idx >= argc) return "";
                const AgdVal& v = stack[arg_base + idx];
                if (v.type == ValType::STRING) return strs[v.str_id];
                if (v.type == ValType::INT) return to_string(v.i);
                if (v.type == ValType::DOUBLE) return to_string(v.d);
                if (v.type == ValType::BOOL) return v.b ? "true" : "false";
                return "";
            };

            AgdVal ret = AgdVal::fromInt(0);
            switch (gui_id) {
                case 1:  ret = AgdVal::fromBool(gui.openWindow(gs(0), gi(1, 640), gi(2, 480))); break;
                case 2:  ret = AgdVal::fromBool(gui.isOpen()); break;
                case 3:  gui.poll(); break;
                case 4:  gui.clear(gi(0), gi(1), gi(2)); break;
                case 5:  gui.rect(gi(0), gi(1), gi(2), gi(3), gi(4, 255), gi(5, 255), gi(6, 255)); break;
                case 6:  gui.rectOutline(gi(0), gi(1), gi(2), gi(3), gi(4, 1), gi(5, 255), gi(6, 255), gi(7, 255)); break;
                case 7:  gui.roundRect(gi(0), gi(1), gi(2), gi(3), gi(4, 8), gi(5, 255), gi(6, 255), gi(7, 255)); break;
                case 8:  gui.line(gi(0), gi(1), gi(2), gi(3), gi(4, 1), gi(5, 255), gi(6, 255), gi(7, 255)); break;
                case 9:  gui.circle(gi(0), gi(1), gi(2), gi(3, 255), gi(4, 255), gi(5, 255)); break;
                case 10: gui.text(gi(0), gi(1), gs(2), gi(3, 16), gi(4, 255), gi(5, 255), gi(6, 255)); break;
                case 11: gui.present(); break;
                case 12: ret = AgdVal::fromInt(gui.mouseX()); break;
                case 13: ret = AgdVal::fromInt(gui.mouseY()); break;
                case 14: ret = AgdVal::fromBool(gui.mouseDown()); break;
                case 15: ret = AgdVal::fromBool(gui.mouseClicked()); break;
                case 16: ret = AgdVal::fromBool(gui.keyDown(gi(0))); break;
                case 17: ret = AgdVal::fromInt(gui.lastKey()); break;
                case 18: gui.sleepMs(gi(0, 16)); break;
                case 19: gui.close(); break;
            }

            for (int i = 0; i < argc; i++) release_temp(stack[arg_base + i]);
            if (keep) stack[sp++] = ret;
            else release_temp(ret);
            DISPATCH();
        }

        L_PRINT: {
            AgdVal v = stack[--sp];
            char end_ch = (inst->a == 1) ? '\n' : ' ';
            printVal(v, strs, funcs);
            cout << end_ch;
            release_temp(v);
            DISPATCH();
        }

        L_INPUT_GLOBAL:
        L_INPUT_LOCAL: {
            AgdVal& target = (inst->op == OpCode::INPUT_LOCAL) ? locals[bp + inst->a] : globals[inst->a];
            AgdVal old_val = target;
            readInputValue(target, strs);
            dec_ref(old_val);
            DISPATCH();
        }

        L_LIST_NEW: {
            int count = inst->a;
            int id = alloc_list();
            auto& vec = list_pool[id];
            vec.resize(count);
            for (int i = count - 1; i >= 0; i--) {
                vec[i] = take_ownership(stack[--sp]);
            }
            stack[sp++] = AgdVal::fromList(id, true);
            DISPATCH();
        }

        // Polymorphic `container[key_or_idx]` for both LIST and MAP (Borrows element!)
        L_LIST_GET: {
            AgdVal key_val = stack[--sp];
            AgdVal& c_var = (inst->b == 1) ? locals[bp + inst->a] : globals[inst->a];

            if (c_var.type == ValType::MAP) {
                auto& mp = map_pool[c_var.map_id].entries;
                AgdMapKey mk = makeMapKey(key_val, strs);
                auto it = mp.find(mk);
                if (it != mp.end()) stack[sp++] = it->second.second;
                else stack[sp++] = AgdVal::fromInt(0);
            } else if (c_var.type == ValType::LIST) {
                long long idx = (long long)key_val.asNum();
                auto& vec = list_pool[c_var.list_id];
                if (idx >= 0 && idx < (long long)vec.size()) stack[sp++] = vec[idx];
                else { cout << "Runtime Error: List index " << idx << " out of bounds\n"; stack[sp++] = AgdVal::fromInt(0); }
            } else {
                cout << "Runtime Error: Indexing [] requires a list or map\n";
                stack[sp++] = AgdVal::fromInt(0);
            }
            release_temp(key_val);
            DISPATCH();
        }

        // Polymorphic `container[key_or_idx] = val` for both LIST and MAP
        L_LIST_SET: {
            AgdVal val = stack[--sp];
            AgdVal key_val = stack[--sp];
            AgdVal& c_var = (inst->b == 1) ? locals[bp + inst->a] : globals[inst->a];

            if (c_var.type == ValType::MAP) {
                auto& mp = map_pool[c_var.map_id].entries;
                AgdMapKey mk = makeMapKey(key_val, strs);
                AgdVal owned_k = take_ownership(key_val);
                AgdVal owned_v = take_ownership(val);
                auto it = mp.find(mk);
                if (it != mp.end()) {
                    dec_ref(it->second.first);
                    dec_ref(it->second.second);
                    it->second = {owned_k, owned_v};
                } else {
                    mp.emplace(std::move(mk), make_pair(owned_k, owned_v));
                }
            } else if (c_var.type == ValType::LIST) {
                long long idx = (long long)key_val.asNum();
                auto& vec = list_pool[c_var.list_id];
                if (idx >= 0 && idx < (long long)vec.size()) {
                    AgdVal old_item = vec[idx];
                    vec[idx] = take_ownership(val);
                    dec_ref(old_item);
                } else {
                    cout << "Runtime Error: List index " << idx << " out of bounds\n";
                    release_temp(val);
                }
                release_temp(key_val);
            } else {
                cout << "Runtime Error: Index assignment []= requires a list or map\n";
                release_temp(val);
                release_temp(key_val);
            }
            DISPATCH();
        }

        // =====================================================
        // UNIFIED CONTAINER METHODS (LIST, STACK, PQ, MAP)
        // =====================================================
        L_LIST_METHOD: {
            int mid = inst->a, slot = inst->b;
            bool is_loc = (inst->c & 2) != 0, keep = (inst->c & 1) != 0;
            int argc = (int)inst->imm_i;
            int arg_base = sp - argc;
            sp = arg_base;

            AgdVal& c_var = is_loc ? locals[bp + slot] : globals[slot];
            AgdVal ret = AgdVal::fromInt(0);

            auto less_fn = [&](const AgdVal& a, const AgdVal& b) {
                return agdValLess(a, b, strs, list_pool);
            };
            auto greater_fn = [&](const AgdVal& a, const AgdVal& b) {
                return agdValLess(b, a, strs, list_pool);
            };

            // 1. STACK METHODS
            if (c_var.type == ValType::STACK) {
                auto& st = stack_pool[c_var.stack_id];
                switch (mid) {
                    case 1:
                    case 2:
                    case 23: // push
                        if (argc >= 1) {
                            st.push_back(take_ownership(stack[arg_base]));
                            stack[arg_base] = AgdVal::fromInt(0);
                        }
                        break;
                    case 6:
                    case 24: // pop (Transfers element ownership from stack to caller!)
                        if (!st.empty()) {
                            ret = st.back();
                            st.pop_back();
                            if (keep) ret.is_owned = true;
                            else dec_ref(ret);
                        } else {
                            cout << "Runtime Error: pop() on empty stack\n";
                        }
                        break;
                    case 9:
                    case 25: // top / peek (Borrows element!)
                        if (!st.empty()) ret = st.back();
                        else cout << "Runtime Error: top() on empty stack\n";
                        break;
                    case 4: ret = AgdVal::fromInt((long long)st.size()); break;
                    case 13:
                        for (const auto& item : st) dec_ref(item);
                        st.clear();
                        break;
                    case 14: ret = AgdVal::fromBool(st.empty()); break;
                    default: break;
                }
                for (int i = 0; i < argc; i++) release_temp(stack[arg_base + i]);
                if (keep) stack[sp++] = ret;
                DISPATCH();
            }

            // 2. PRIORITY QUEUE (PQ) METHODS
            if (c_var.type == ValType::PQ) {
                auto& pq = pq_pool[c_var.pq_id];
                switch (mid) {
                    case 1:
                    case 2:
                    case 23: // push
                        if (argc >= 1) {
                            pq.heap.push_back(take_ownership(stack[arg_base]));
                            stack[arg_base] = AgdVal::fromInt(0);
                            if (pq.is_min) std::push_heap(pq.heap.begin(), pq.heap.end(), greater_fn);
                            else std::push_heap(pq.heap.begin(), pq.heap.end(), less_fn);
                        }
                        break;
                    case 6:
                    case 24: // pop
                        if (!pq.heap.empty()) {
                            if (pq.is_min) std::pop_heap(pq.heap.begin(), pq.heap.end(), greater_fn);
                            else std::pop_heap(pq.heap.begin(), pq.heap.end(), less_fn);
                            ret = pq.heap.back();
                            pq.heap.pop_back();
                            if (keep) ret.is_owned = true;
                            else dec_ref(ret);
                        } else {
                            cout << "Runtime Error: pop() on empty priority queue\n";
                        }
                        break;
                    case 8:
                    case 25: // top / peek
                        if (!pq.heap.empty()) ret = pq.heap.front();
                        else cout << "Runtime Error: top() on empty priority queue\n";
                        break;
                    case 4: ret = AgdVal::fromInt((long long)pq.heap.size()); break;
                    case 13:
                        for (const auto& item : pq.heap) dec_ref(item);
                        pq.heap.clear();
                        break;
                    case 14: ret = AgdVal::fromBool(pq.heap.empty()); break;
                    default: break;
                }
                for (int i = 0; i < argc; i++) release_temp(stack[arg_base + i]);
                if (keep) stack[sp++] = ret;
                DISPATCH();
            }

            // 3. MAP / DICT METHODS
            if (c_var.type == ValType::MAP) {
                auto& mp = map_pool[c_var.map_id].entries;
                switch (mid) {
                    case 1:  // emplace(key, val)
                    case 11: // set(key, val) / put(key, val)
                    case 21: // insert(key, val)
                        if (argc >= 2) {
                            AgdMapKey mk = makeMapKey(stack[arg_base], strs);
                            AgdVal owned_k = take_ownership(stack[arg_base]);
                            AgdVal owned_v = take_ownership(stack[arg_base + 1]);
                            stack[arg_base] = AgdVal::fromInt(0);
                            stack[arg_base + 1] = AgdVal::fromInt(0);
                            auto it = mp.find(mk);
                            if (it != mp.end()) {
                                dec_ref(it->second.first);
                                dec_ref(it->second.second);
                                it->second = {owned_k, owned_v};
                            } else {
                                mp.emplace(std::move(mk), make_pair(owned_k, owned_v));
                            }
                        }
                        break;
                    case 10: // get(key, [default]) / at(key)
                        if (argc >= 1) {
                            AgdMapKey mk = makeMapKey(stack[arg_base], strs);
                            auto it = mp.find(mk);
                            if (it != mp.end()) ret = it->second.second;
                            else if (argc >= 2) {
                                ret = stack[arg_base + 1];
                                if (keep && stack[arg_base + 1].is_owned) stack[arg_base + 1] = AgdVal::fromInt(0);
                            } else ret = AgdVal::fromInt(0);
                        }
                        break;
                    case 17: // count(key)
                    case 18: // contains(key) / has(key)
                        if (argc >= 1) {
                            AgdMapKey mk = makeMapKey(stack[arg_base], strs);
                            bool exists = (mp.find(mk) != mp.end());
                            ret = (mid == 17) ? AgdVal::fromInt(exists ? 1 : 0) : AgdVal::fromBool(exists);
                        }
                        break;
                    case 12: // erase(key) / remove(key)
                        if (argc >= 1) {
                            AgdMapKey mk = makeMapKey(stack[arg_base], strs);
                            auto it = mp.find(mk);
                            if (it != mp.end()) {
                                dec_ref(it->second.first);
                                dec_ref(it->second.second);
                                mp.erase(it);
                                ret = AgdVal::fromBool(true);
                            } else {
                                ret = AgdVal::fromBool(false);
                            }
                        }
                        break;
                    case 4: ret = AgdVal::fromInt((long long)mp.size()); break;
                    case 13:
                        for (const auto& kv : mp) {
                            dec_ref(kv.second.first);
                            dec_ref(kv.second.second);
                        }
                        mp.clear();
                        break;
                    case 14: ret = AgdVal::fromBool(mp.empty()); break;
                    case 26: { // keys() -> returns owned LIST of all keys
                        if (keep) {
                            int id = alloc_list();
                            auto& kvec = list_pool[id];
                            kvec.reserve(mp.size());
                            for (const auto& kv : mp) {
                                inc_ref(kv.second.first);
                                kvec.push_back(kv.second.first);
                            }
                            ret = AgdVal::fromList(id, true);
                        }
                        break;
                    }
                    case 27: { // values() -> returns owned LIST of all values
                        if (keep) {
                            int id = alloc_list();
                            auto& vvec = list_pool[id];
                            vvec.reserve(mp.size());
                            for (const auto& kv : mp) {
                                inc_ref(kv.second.second);
                                vvec.push_back(kv.second.second);
                            }
                            ret = AgdVal::fromList(id, true);
                        }
                        break;
                    }
                    default: break;
                }
                for (int i = 0; i < argc; i++) release_temp(stack[arg_base + i]);
                if (keep) stack[sp++] = ret;
                DISPATCH();
            }

            // 4. LIST METHODS (Default)
            if (c_var.type != ValType::LIST) {
                dec_ref(c_var);
                c_var = AgdVal::fromList(alloc_list(), false);
            }
            int lid = c_var.list_id;

            switch (mid) {
                case 1: if (argc >= 2) {
                    long long pos = (long long)stack[arg_base + 1].asNum();
                    if (pos < 0) pos = 0;
                    else if (pos > (long long)list_pool[lid].size()) pos = list_pool[lid].size();
                    list_pool[lid].insert(list_pool[lid].begin() + pos, take_ownership(stack[arg_base]));
                    stack[arg_base] = AgdVal::fromInt(0);
                } break;
                case 2:
                case 23: // push / push_back / emplace_back
                    if (argc >= 1) {
                        list_pool[lid].push_back(take_ownership(stack[arg_base]));
                        stack[arg_base] = AgdVal::fromInt(0);
                    }
                    break;
                case 3: if (argc >= 1) {
                    list_pool[lid].insert(list_pool[lid].begin(), take_ownership(stack[arg_base]));
                    stack[arg_base] = AgdVal::fromInt(0);
                } break;
                case 4: ret = AgdVal::fromInt((long long)list_pool[lid].size()); break;
                case 5: if (argc >= 1) {
                    AgdVal tgt = stack[arg_base]; long long f = -1;
                    for (size_t i = 0; i < list_pool[lid].size(); i++) {
                        if (list_pool[lid][i].equals(tgt, strs)) { f = (long long)i; break; }
                    }
                    ret = AgdVal::fromInt(f);
                } break;
                case 6:
                case 24: // pop / pop_back
                    if (!list_pool[lid].empty()) {
                        ret = list_pool[lid].back();
                        list_pool[lid].pop_back();
                        if (keep) ret.is_owned = true;
                        else dec_ref(ret);
                    }
                    break;
                case 7: // pop_front
                    if (!list_pool[lid].empty()) {
                        ret = list_pool[lid].front();
                        list_pool[lid].erase(list_pool[lid].begin());
                        if (keep) ret.is_owned = true;
                        else dec_ref(ret);
                    }
                    break;
                case 8: if (!list_pool[lid].empty()) ret = list_pool[lid].front(); break;
                case 9:
                case 25: // back / top / peek
                    if (!list_pool[lid].empty()) ret = list_pool[lid].back();
                    break;
                case 10: if (argc >= 1) {
                    long long pos = (long long)stack[arg_base].asNum();
                    if (pos >= 0 && pos < (long long)list_pool[lid].size()) ret = list_pool[lid][pos];
                } break;
                case 11: if (argc >= 2) {
                    long long pos = (long long)stack[arg_base].asNum();
                    if (pos >= 0 && pos < (long long)list_pool[lid].size()) {
                        AgdVal old_item = list_pool[lid][pos];
                        list_pool[lid][pos] = take_ownership(stack[arg_base + 1]);
                        stack[arg_base + 1] = AgdVal::fromInt(0);
                        dec_ref(old_item);
                    }
                } break;
                case 12: if (argc >= 1) {
                    long long pos = (long long)stack[arg_base].asNum();
                    if (pos >= 0 && pos < (long long)list_pool[lid].size()) {
                        AgdVal old_item = list_pool[lid][pos];
                        list_pool[lid].erase(list_pool[lid].begin() + pos);
                        dec_ref(old_item);
                    }
                } break;
                case 13:
                    for (const auto& item : list_pool[lid]) dec_ref(item);
                    list_pool[lid].clear();
                    break;
                case 14: ret = AgdVal::fromBool(list_pool[lid].empty()); break;
                case 15: std::sort(list_pool[lid].begin(), list_pool[lid].end(), less_fn); break;
                case 16: std::reverse(list_pool[lid].begin(), list_pool[lid].end()); break;
                case 17: if (argc >= 1) {
                    AgdVal tgt = stack[arg_base]; long long cnt = 0;
                    for (const auto& item : list_pool[lid]) if (item.equals(tgt, strs)) cnt++;
                    ret = AgdVal::fromInt(cnt);
                } break;
                case 18: if (argc >= 1) {
                    AgdVal tgt = stack[arg_base]; bool f = false;
                    for (const auto& item : list_pool[lid]) if (item.equals(tgt, strs)) { f = true; break; }
                    ret = AgdVal::fromBool(f);
                } break;
                case 19: if (argc >= 1) {
                    long long n = (long long)stack[arg_base].asNum();
                    if (n >= 0) {
                        if ((size_t)n < list_pool[lid].size()) {
                            for (size_t i = (size_t)n; i < list_pool[lid].size(); i++) dec_ref(list_pool[lid][i]);
                        }
                        list_pool[lid].resize((size_t)n, AgdVal::fromInt(0));
                    }
                } break;
                case 20: if (argc >= 2) {
                    long long i = (long long)stack[arg_base].asNum(), j = (long long)stack[arg_base + 1].asNum();
                    if (i >= 0 && i < (long long)list_pool[lid].size() && j >= 0 && j < (long long)list_pool[lid].size())
                        std::swap(list_pool[lid][i], list_pool[lid][j]);
                } break;
                case 21: if (argc >= 2) {
                    long long pos = (long long)stack[arg_base].asNum();
                    if (pos < 0) pos = 0;
                    else if (pos > (long long)list_pool[lid].size()) pos = list_pool[lid].size();
                    list_pool[lid].insert(list_pool[lid].begin() + pos, take_ownership(stack[arg_base + 1]));
                    stack[arg_base + 1] = AgdVal::fromInt(0);
                } break;
                case 22: {
                    if (keep) {
                        int new_id = alloc_list();
                        const auto& src = list_pool[lid];
                        auto& dst = list_pool[new_id];
                        dst.resize(src.size());
                        for (size_t i = 0; i < src.size(); i++) {
                            inc_ref(src[i]);
                            dst[i] = src[i];
                        }
                        ret = AgdVal::fromList(new_id, true);
                    }
                } break;
                case 28: std::sort(list_pool[lid].begin(), list_pool[lid].end(), greater_fn); break;
                case 29: if (argc >= 1) {
                    bool found = std::binary_search(list_pool[lid].begin(), list_pool[lid].end(), stack[arg_base], less_fn);
                    ret = AgdVal::fromBool(found);
                } break;
                case 30: if (argc >= 1) {
                    auto it = std::lower_bound(list_pool[lid].begin(), list_pool[lid].end(), stack[arg_base], less_fn);
                    ret = AgdVal::fromInt((long long)(it - list_pool[lid].begin()));
                } break;
                case 31: if (argc >= 1) {
                    auto it = std::upper_bound(list_pool[lid].begin(), list_pool[lid].end(), stack[arg_base], less_fn);
                    ret = AgdVal::fromInt((long long)(it - list_pool[lid].begin()));
                } break;
            }

            for (int i = 0; i < argc; i++) release_temp(stack[arg_base + i]);
            if (keep) stack[sp++] = ret;
            DISPATCH();
        }

        // ==========================================
        // V8-STYLE HIDDEN CLASSES (STRUCTS / OBJECTS)
        // ==========================================
        L_OBJ_NEW: {
            int id = alloc_obj();
            stack[sp++] = AgdVal::fromObj(id, true);
            DISPATCH();
        }

        L_OBJ_GET: {
            AgdVal obj_ref = stack[--sp];
            if (obj_ref.type != ValType::OBJECT) {
                cout << "Runtime Error: Variable is not a struct/object\n";
                release_temp(obj_ref);
                stack[sp++] = AgdVal::fromInt(0);
                DISPATCH();
            }

            int str_id = inst->a;
            AgdObject& obj = obj_pool[obj_ref.obj_id];
            AgdVal res = AgdVal::fromInt(0);

            auto it = shape_pool[obj.shape_id].prop_offsets.find(str_id);
            if (it != shape_pool[obj.shape_id].prop_offsets.end()) {
                res = obj.fields[it->second];
                if (obj_ref.is_owned && res.isHeapType()) {
                    inc_ref(res);
                    res.is_owned = true;
                }
            }
            release_temp(obj_ref);
            stack[sp++] = res;
            DISPATCH();
        }

        L_OBJ_SET: {
            AgdVal obj_ref = stack[--sp];
            AgdVal val = stack[--sp];
            if (obj_ref.type != ValType::OBJECT) {
                cout << "Runtime Error: Variable is not a struct/object\n";
                release_temp(val);
                release_temp(obj_ref);
                DISPATCH();
            }

            int str_id = inst->a;
            AgdObject& obj = obj_pool[obj_ref.obj_id];
            ObjectShape& current_shape = shape_pool[obj.shape_id];
            AgdVal owned_val = take_ownership(val);

            auto it = current_shape.prop_offsets.find(str_id);
            if (it != current_shape.prop_offsets.end()) {
                AgdVal old_field = obj.fields[it->second];
                obj.fields[it->second] = owned_val;
                dec_ref(old_field);
            } else {
                auto trans_it = current_shape.transitions.find(str_id);
                if (trans_it != current_shape.transitions.end()) {
                    obj.shape_id = trans_it->second;
                    obj.fields.push_back(owned_val);
                } else {
                    int new_shape_id = (int)shape_pool.size();
                    ObjectShape new_shape = current_shape;
                    new_shape.prop_offsets[str_id] = (int)obj.fields.size();
                    new_shape.transitions.clear();

                    shape_pool[obj.shape_id].transitions[str_id] = new_shape_id;
                    shape_pool.push_back(std::move(new_shape));

                    obj.shape_id = new_shape_id;
                    obj.fields.push_back(owned_val);
                }
            }
            release_temp(obj_ref);
            DISPATCH();
        }

        L_CONST_FUNC:
            stack[sp++] = AgdVal::fromFunc(inst->a);
            DISPATCH();

        L_OBJ_CALL: {
            AgdVal obj_ref = stack[--sp];
            int argc = inst->b;
            if (obj_ref.type != ValType::OBJECT) {
                cout << "Runtime Error: Attempt to call method on non-object\n";
                for (int i = 0; i < argc; i++) release_temp(stack[--sp]);
                release_temp(obj_ref);
                DISPATCH();
            }

            int str_id = inst->a;
            AgdObject& obj = obj_pool[obj_ref.obj_id];

            auto it = shape_pool[obj.shape_id].prop_offsets.find(str_id);
            if (it == shape_pool[obj.shape_id].prop_offsets.end()) {
                cout << "Runtime Error: Method not found on object\n";
                for (int i = 0; i < argc; i++) release_temp(stack[--sp]);
                release_temp(obj_ref);
                DISPATCH();
            }

            AgdVal func_val = obj.fields[it->second];
            if (func_val.type != ValType::FUNCTION) {
                cout << "Runtime Error: Property is not a function\n";
                for (int i = 0; i < argc; i++) release_temp(stack[--sp]);
                release_temp(obj_ref);
                DISPATCH();
            }

            int fid = func_val.func_id;
            const FuncProto& fn = funcs[fid];
            bool keep_ret = (inst->c == 1);

            int new_bp = (fp == 0) ? 0 : (bp + funcs[call_stack[fp - 1].func_id].local_count);
            AgdVal old_this = locals[new_bp + 0];
            locals[new_bp + 0] = take_ownership(obj_ref);
            dec_ref(old_this);

            for (int i = argc - 1; i >= 0; i--) {
                AgdVal arg_val = stack[--sp];
                if (i + 1 < fn.param_count) {
                    AgdVal old_loc = locals[new_bp + i + 1];
                    locals[new_bp + i + 1] = take_ownership(arg_val);
                    dec_ref(old_loc);
                } else {
                    release_temp(arg_val);
                }
            }

            call_stack[fp++] = {ip, bp, fid, pending_ref_start, 0, keep_ret};
            bp = new_bp;
            ip = fn.entry_ip;
            DISPATCH();
        }

        L_HALT:
            gui.close();
            for (int i = 0; i < module.num_globals; i++) {
                dec_ref(globals[i]);
                globals[i] = AgdVal::fromInt(0);
            }
            cout << flush;
            return;

        #undef DISPATCH
    }
};