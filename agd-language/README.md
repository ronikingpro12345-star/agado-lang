# AGD Language Support

Syntax highlighting and editor support for the Agado (`.agd`) programming language.

## Features
* Highlights keywords and directives (`using:`, `import:`, `as`, `let:`, `list:`, `func:`, `struct`, `if`, `for:`, `while`, `return`, `break`, `continue`)
* Highlights I/O statements (`op:`, `ip:`), built-in libraries (`ioput`, `math`, `algo`, `algorithum`, `gui`), and native/container methods
* Highlights functions, struct fields, strings with escape sequences, numbers, booleans, operators, and `//` comments
* Auto-closing brackets/quotes and `Ctrl + /` line comment toggling

## Example
```agd
using: ioput;
using: gui as g;
import: "lib/agd_gui" as ui;

func: add = [] (a, b) {
    return a + b;
}

let: total = 0;
for: 0; 1(i < 5) {
    total = add(total, i);
}
op: "Total:", total;
```

## Changelog
* **0.0.2** — Updated grammar for modules, structs, containers, GUI natives, `//` comments, and function/property highlighting.
* **0.0.1** — Initial release.