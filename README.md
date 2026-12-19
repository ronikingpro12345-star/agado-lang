<h1>
  <img src="agd-language/icons/agd-dark.svg" width="32" align="absmiddle" alt="Agado Logo">
  Agado Programming Language (<code>.agd</code>)
</h1>

> **A fast, custom-built programming language powered by a C++20 direct-threaded bytecode virtual machine, flat-array ARC memory pools, V8-style object shapes, a lazy module linker, and a native Win32 GUI backend.**

---

## Core Architecture

Agado compiles source files into a flat bytecode image, frees the entire AST before execution begins, and runs 100% on its custom virtual machine (`BytecodeVM`):

* **Direct-Threaded Bytecode VM:** Uses computed `goto` dispatch (`bytecode.hpp`) with 16-byte tagged values (`AgdVal`) and fused loop superinstructions (`ADD_GLOBAL_INT`, `FOR_STEP_LT_GI`, `FOR_STEP_LT_GG`).
* **Deterministic Pool-Based Memory Management:** Stores lists, stacks, priority queues, maps, and objects in contiguous flat-array pools with O(1) free-list recycling, runtime borrow/move ownership flags, and end-of-iteration loop scope drops.
* **V8-Style Hidden Classes (Structs):** Dynamic `struct` objects share property layouts via shape transition tables and support first-class function fields (`obj.method()`).
* **Scoped Function Isolation:** Functions explicitly declare whether they are strictly isolated (`[]`) or capture module globals (`[&]`), and support pass-by-reference parameters (`&param`).
* **Lazy Static Module Linker:** `import:` indexes modules and compiles only the functions and globals actually referenced by the program.
* **Native Libraries & GUI Backend:** Built-in `math`, `algorithum` (`list`, `stack`, `min_pq`, `max_pq`, `map`, `sort`, `binary_search`, `lower_bound`, `upper_bound`), and a double-buffered Win32 GDI `gui` backend (`agd_gui.hpp` / `agd_gui.cpp`) powering an `.agd`-written widget library (`lib/agd_gui.agd`).

---

## Project Structure

```text
.
├── agado_ip_pl.cpp      # VM entry point, file loader, AST cleanup & benchmark timer
├── ast.hpp / ast.cpp    # Tokenizer and precedence-climbing AST parser
├── bytecode.hpp         # Lazy module linker, bytecode compiler & direct-threaded VM
├── agd_gui.hpp / .cpp   # Double-buffered Win32 GDI window, drawing & input backend
├── lib/                 # Standard library modules written in Agado
│   ├── agd_gui.agd      # Buttons, sliders, panels & UI helpers
│   ├── agdchess.agd     # Chess engine written in .agd
│   ├── agdgraph.agd     # Graph algorithms
│   ├── agdnum.agd       # Numerical utilities
│   ├── agdsci.agd       # Scientific helpers
│   ├── agdstat.agd      # Statistics helpers
│   └── agtouch.agd      # Helper module
├── agd-language/        # VS Code syntax highlighting extension (v0.0.2)
└── test_gui.agd         # Interactive native GUI demo
```

---

## Quick Syntax Overview

```agd
using: ioput;
using: algorithum as al;
import: "lib/agd_gui" as ui;

// Isolated function [] vs global-capturing function [&]
func: add = [] (a, b) {
    return a + b;
}

// Variables, lists, and structs
let: total = 0;
list: nums = [5, 2, 9, 1];
al.sort(nums);

let: p = struct;
p.name = "Agado";
p.version = 2;

// Agado loop syntax: for: start; step(condition)
for: 0; 1(i < nums.size()) {
    total = add(total, nums[i]);
}

op: p.name, "sum =", total;
```

---

## Build & Run (Windows / MSYS2 GCC)

Requires **GCC / MinGW-w64** with **C++20** support on Windows:

```powershell
# Build the optimized Agado VM + Win32 GUI backend
g++ -O3 -march=native -std=c++20 agado_ip_pl.cpp ast.cpp agd_gui.cpp -lgdi32 -luser32 -o agado.exe

# Run any .agd script
.\agado.exe test_gui.agd
```

### VS Code Extension (`agd-language`)
Syntax highlighting for `.agd` files is included in `agd-language/`:
```powershell
cd agd-language
code --install-extension agd-language-0.0.2.vsix --force
```

---

## Development Notes
Designed and architected as an ongoing systems-programming project, combining custom VM design with AI-assisted rapid prototyping and iteration.

## License
Distributed under the **GNU Lesser General Public License v2.1** — see [LICENSE](LICENSE).