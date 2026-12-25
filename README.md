# INTENT Native Core

INTENT is a small, native-implemented programming language. The C++17
interpreter executes `.in` files through a lexer, recursive-descent parser,
AST, and runtime. It does not invoke Python to execute INTENT programs.

## Project status

This is an experimental alpha, not a stable v1.0 release. The MinGW-w64
build and current regression suite have been tested locally. The MSVC/CMake
workflow is configured but has not yet been verified by a completed CI run.
File access is not sandboxed; only run programs you trust.

## Features

- `number`, `string`, `boolean`, and `number[]` values; typed declarations
- Arithmetic, comparisons, equality, string concatenation, and array indexing/mutation
- Boolean `and`, `or`, `not` with short-circuit evaluation
- `show`, `if`/`else`, `while`, `break`, and `continue`
- User-defined typed-parameter functions, recursion, and return values
- Lexical block scopes; assignments update the nearest visible declaration
- Runtime and syntax diagnostics with source line numbers
- Built-ins: `length`, `toString`, `toNumber`, `abs`, `sqrt`, `min`, `max`,
  `readFile`, `writeFile`, `appendFile`, and `fileExists`
- Relative `.in` module imports and the bundled `stdlib` directory
- Division-by-zero checks and a one-million-iteration per-loop safety limit

Arrays currently contain numbers only. `return` is valid only inside a
function; loop-control statements are valid only inside loops.

## Build on Windows 10/11

Install a C++17 toolchain such as MSYS2 MinGW-w64 (UCRT64), and ensure the
directory containing `g++.exe` is on `PATH`. Then, from the project directory:

```bat
build.bat
build\intent.exe examples\hello.in
```

The direct compiler command is:

```bat
g++ -std=c++17 -O2 -Wall -Wextra -pedantic -Icompiler\include compiler\main.cpp compiler\lexer\lexer.cpp compiler\parser\parser.cpp compiler\runtime\runtime.cpp -o build\intent.exe
```

Alternatively, use CMake:

```bat
cmake -S . -B build-cmake
cmake --build build-cmake --config Release
ctest --test-dir build-cmake -C Release --output-on-failure
```

The Windows CI workflow is configured to build and run the test suite with
both MSVC and MinGW-w64. The workflow needs a successful run before those
toolchains can be considered verified; the local build documented above has
been verified with MinGW.

## Tests

With Python 3 and a built executable:

```bat
python tests\run_tests.py build\intent.exe
```

or run `run_tests.bat`. The automated suite covers existing v0.11 behavior,
logical short-circuiting, scopes, loop control, recursion, built-ins, imports,
file I/O, and diagnostics. A test is only considered passed when the executable
runs and its output/exit status match the expected behavior.

## Language examples

```intent
number[] values = [4, 8, 15]
show length(values)

boolean shouldRun = true and not false
if shouldRun {
    show values[1]
}

function double(number value) {
    return value * 2
}
show double(21)
```

Import a module by a quoted path. The path is tried relative to the importing
file, the current working directory, and the project's `stdlib` directory:

```intent
import "../stdlib/math.in"
show square(9)
```

File paths for `readFile`, `writeFile`, and `appendFile` are relative to the
currently executing `.in` file. `writeFile(path, contents)` truncates/creates;
`appendFile(path, contents)` appends/creates. Both return `true` on success and
raise a line-numbered error on failure. `fileExists(path)` returns a boolean.

See `examples\` for runnable programs and `stdlib\math.in` for a library module.

## Energy-aware development

The interpreter avoids repeatedly tokenizing or parsing a loaded module in the
same execution and uses hash-based symbol lookup. These are implementation
choices, not a measured energy-savings claim. Performance and energy use depend
on workload, compiler, host, and measurement setup. No energy improvement is
claimed without repeatable measurements against a documented baseline.

For future comparisons, benchmark representative programs with fixed compiler
flags and inputs, warm-up runs, repeated measurements, and an external
power/energy measurement tool. Report runtime and energy separately; do not
infer energy from execution time alone.

An optional repeated wall-time comparison for a small summation workload is
available with `python benchmarks\run_comparison.py build\intent.exe`. It
compares end-to-end command execution against an equivalent Python loop, checks
the result, and discards one warm-up run. This is a timing tool, not an energy
benchmark and not a general language-performance result.

## Current project layout

- `compiler\main.cpp` — command-line entry point
- `compiler\include\intent\` — public token, AST, lexer, parser, and runtime interfaces
- `compiler\lexer\lexer.cpp` — lexer implementation
- `compiler\parser\parser.cpp` — AST construction and parser implementation
- `compiler\runtime\runtime.cpp` — interpreter execution and built-ins
- `stdlib\` — importable standard library modules
- `examples\` — runnable `.in` programs
- `tests\run_tests.py` — automated black-box regression tests
- `build.bat`, `run_tests.bat`, `CMakeLists.txt` — build and test entry points
- `LICENSE` — MIT License
- `docs\roadmap.md` — follow-up roadmap and known boundaries

The MIT License does not include an express patent license. Publicly publishing
the project may affect future patent options; consult an Indian patent
professional before release if patent protection is important to you.
