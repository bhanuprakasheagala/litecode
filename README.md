# Litecode

Litecode is a from-scratch interpreter project inspired by [Crafting Interpreters](https://craftinginterpreters.com/) by Robert Nystrom.

The primary implementation is a **C++17 tree-walk interpreter** with scanner, parser, resolver, and runtime fully connected. The repository also includes an experimental **C++ bytecode VM path**.

This root README is the **high-level guide** for the entire project.
Detailed deep-dives are split into per-module READMEs.

---

## What This Project Is

Litecode is a learning-focused language implementation project that helps you understand:
- lexical analysis (scanner)
- parsing and AST construction
- static scope resolution
- runtime interpretation
- functions, closures, classes, inheritance

If you are a beginner, this repo is meant to be read layer-by-layer.

---

## Documentation Map

Read in this order:

1. **Project overview (this file)**
2. [1-overview.md](docs/1-overview.md)
3. [2-architecture.md](docs/2-architecture.md)
4. [3-language-reference.md](docs/3-language-reference.md)
5. [4-runtime-and-execution.md](docs/4-runtime-and-execution.md)
6. [5-developer-guide.md](docs/5-developer-guide.md)
7. [6-testing-validation.md](docs/6-testing-validation.md)
8. [7-roadmap-status.md](docs/7-roadmap-status.md)

Module-specific deep dives are still available in the per-module READMEs for source-level reference:

- [Lexer Deep Dive](lexer/README.md)
- [Parser + AST Deep Dive](parser/README.md)
- [Resolver Deep Dive](resolver/README.md)
- [Interpreter Runtime Deep Dive](interpreter/README.md)
- [Bytecode VM Guide](bytecode/README.md)

---

## High-Level Architecture

```mermaid
flowchart TD
  A["Source (.lox)"] --> B["Scanner / Lexer"]
  B --> C["Token stream"]
  C --> D["Parser"]
  D --> E["AST (Expr + Stmt)"]
  E --> F["Resolver (scope binding)"]
  F --> G["Interpreter (tree-walk runtime)"]
  G --> H["stdout / stderr / exit code"]
  E --> I["Bytecode compiler (--vm)"] --> J["Chunk + VM"]
  J --> H
```

Core execution order in `main.cpp`:
1. Scan source into tokens.
2. Parse tokens into statements AST.
3. Resolve lexical scope/static constraints.
4. Execute with interpreter.

---

## Repository Layout

```text
litecode/
  lexer/         # scanner/tokenization module + docs
  parser/        # AST + recursive descent parser + docs
  resolver/      # lexical scope resolver + docs
  interpreter/   # runtime/evaluator + docs
  tests/         # unit and integration tests + docs
  scripts/       # smoke/regression scripts
  docs/          # status documents
  main.cpp       # entrypoint (file mode + REPL)
```

---

## Implemented Language Features

- Literals: `nil`, booleans, numbers, strings
- Expressions: arithmetic, comparison, equality, unary, logical operators
- Statements: `print`, `var`, block, `if/else`, `while`, `for`, `return`
- Functions: declarations, calls, closures, recursion
- Classes: instances, fields, methods, `this`, inheritance, `super`
- Native function: `clock()`

For detailed semantics and examples, see [interpreter/README.md](interpreter/README.md).

---

## Build and Run

### Prerequisites
- CMake 3.16+
- C++17 compiler

### Quick build commands

Use the project wrapper script to avoid repeating the configure/build/test steps manually:

```bash
./scripts/build.sh default
./scripts/build.sh default test
./scripts/build.sh asan
./scripts/build.sh asan test
./scripts/build.sh leak
./scripts/build.sh clean
```

The standard build writes to `build`, and the sanitizer build writes to `build-asan` in a separate directory so address-sanitizer artifacts do not mix with the normal build.

`./scripts/build.sh leak` is an optional, tool-dependent memory check. On Linux it prefers `valgrind`; on macOS it prefers the native `leaks` tool. These are advisory diagnostics rather than a required product gate. Interpreter cleanup breaks cycles that pass through tracked environments, but a direct instance self-reference can still form a `shared_ptr` cycle. For routine development, the recommended cross-platform option is still the ASan build: `./scripts/build.sh asan test`.

You can also use the equivalent CMake presets directly:

```bash
cmake --preset default
cmake --build --preset default
cmake --preset asan
cmake --build --preset asan
```

### Run a script file

Use a `.lox` source file when you want to execute a complete program in one shot:

```bash
./build/litecode path/to/file.lox
```

This is the recommended way to run finished programs and is the default product workflow for file-based validation.

The experimental bytecode backend can be selected for supported programs with
`--vm` (or its `--bytecode` alias):

```bash
./build/litecode --vm path/to/file.lox
```

### Run the REPL

Use the interactive prompt when you want to type Lox code line by line:

```bash
./build/litecode
```

The REPL keeps interpreter state between inputs, so definitions from one line can
be used on later lines. For example:

```text
> var name = "Ada";
> print name;
Ada
> fun greet() { print "Hello, " + name; }
> greet();
Hello, Ada
```

Use the built-in commands to manage the interactive session:

- `.help` lists the available commands.
- `.reset` clears variables, functions, classes, and other interpreter state.
- `.quit` exits the prompt.

For example, `.reset` starts a fresh session; after the reset, `name` and
`greet` from the example above are no longer defined:

```text
> .reset
State reset.
> var name = "Grace";
> print name;
Grace
> .quit
```

For longer sessions, you can also request an automatic reset after a number of
successful input batches. The counter starts again after each reset, and failed
inputs do not count. Automatic reset is disabled by default:

```bash
./build/litecode --repl-auto-reset=3
# Or configure it through the environment:
LITECODE_REPL_AUTO_RESET_EVERY=3 ./build/litecode
```

### Debug toggles

These switches print intermediate representations to help you understand or
debug the interpreter pipeline:

- Token output shows the tokens produced by the scanner.
- AST output shows the parsed program structure before resolution and execution.

Enable either or both for a script with command-line flags:

```bash
./build/litecode --dump-tokens sample.lox
./build/litecode --dump-ast sample.lox
./build/litecode --dump-tokens --dump-ast sample.lox
```

The equivalent environment toggles are useful when you want to enable output
without changing the command's arguments:

```bash
LITECODE_DUMP_TOKENS=1 ./build/litecode sample.lox
LITECODE_DUMP_AST=1 ./build/litecode sample.lox
```

The environment toggles are enabled by any value other than the literal `0`
(for example, `1`) and disabled when set to `0` or left unset. These options
also work in the REPL, where they print output for each input batch. Debug
output goes to standard output alongside the program's output; it does not
change the program's behavior.

## Runtime and REPL Options

Parser, resolver, and tree-walk runtime diagnostics use the legacy format by
default. Select structured output with `--diagnostics=structured` or
`LITECODE_STRUCTURED_DIAGNOSTICS=1`; `--diagnostics=legacy` explicitly overrides
the environment setting. Scanner and bytecode compiler/VM diagnostics retain
their own formats.

The tree-walk REPL can reset after a number of successful input batches:

```bash
./build/litecode --repl-auto-reset=100
# Or use LITECODE_REPL_AUTO_RESET_EVERY=100
```

Function and class declaration batches are retained so their AST declarations
remain alive while callables can refer to them. The retained-batch limit
defaults to 32 and is capped at 256; configure it with
`--repl-max-batches=N` or `LITECODE_REPL_MAX_BATCHES=N`. When the limit is
reached, the REPL resets before retaining the next declaration batch. Batches
without function or class declarations are not retained.

---

## Testing and Validation

### Full test suite

```bash
ctest --test-dir build --output-on-failure
```

### Smoke checks

```bash
./scripts/regression_smoke.sh ./build/litecode
```

Detailed test documentation: [Testing and Validation](docs/6-testing-validation.md)

---

## Exit Codes and Error Model

- `64`: command usage error
- `65`: language error (lex/parse/resolve/runtime)
- `66`: file input error (for example missing script)
- `70`: unexpected exception while processing a script
- `1`: unexpected top-level host exception

---

## Progress vs Crafting Interpreters

Current state aligns approximately through late `jlox` chapters:
- scanning, parsing, expressions/statements, control flow
- functions and closures
- resolver and lexical binding
- classes and inheritance (`this`/`super`)

Progress details: [docs/7-roadmap-status.md](docs/7-roadmap-status.md)

---

## Known Tradeoffs

- REPL retains AST batches containing function/class declarations; the retained-batch limit periodically resets the session, though a single large batch can still use substantial memory.
- No tracing garbage collector; cleanup breaks cycles that pass through tracked environments, but direct instance self-references can still form `shared_ptr` cycles.
- Internal naming has a few intentional differences (for example `NILL`, `LEFT_PARENTH`) but is consistent.

---

## Roadmap Direction

### Short-term
- tighten diagnostics and polish docs/examples
- expand targeted edge-case tests

### Mid-term
- improve REPL memory strategy while preserving correctness
- continue optional VM bootstrap work as a secondary implementation path

### Long-term
- evaluate whether the bytecode VM should remain a bootstrap branch or become a future alternative runtime

---

## External References

- [Crafting Interpreters](https://craftinginterpreters.com/)
- [The Lox language (book chapter)](https://craftinginterpreters.com/the-lox-language.html)
- [A Tree-Walk Interpreter (book chapter)](https://craftinginterpreters.com/a-tree-walk-interpreter.html)
- [CMake tutorial](https://cmake.org/cmake/help/latest/guide/tutorial/index.html)
- [GoogleTest docs](https://google.github.io/googletest/)

---

## License

See [LICENSE](LICENSE).
