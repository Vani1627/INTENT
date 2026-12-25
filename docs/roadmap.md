# INTENT Native Core v1.0 roadmap

## Delivered in this interpreter

- Lexer, recursive-descent parser, AST, and runtime for the documented language
- Boolean logic, block scopes, loop control, line-numbered runtime errors
- Typed functions and number-array operations
- Built-ins for strings, numeric helpers, and basic file I/O
- Relative module imports, bundled math module, examples, build entry points,
  and black-box regression tests

## Boundaries to address in later releases

- Arrays are currently `number[]`; strings are byte-oriented for `length()`.
- Imports load into the shared global namespace (there is no module alias syntax).
- File access is unrestricted and should not be used to run untrusted programs.
- The runtime is tree-walk interpreted; bytecode/VM work requires profiling first.
- No energy-efficiency result is asserted. Establish repeatable CPU, allocation,
  and energy benchmarks before making optimization claims.

## Suggested next stages

1. Split the implementation into public headers and lexer/parser/runtime
   translation units while keeping the black-box suite green.
2. Define module namespace/versioning and an explicit standard-library search
   policy.
3. Add source maps, stable diagnostic codes, and resource limits beyond loops.
4. Profile representative workloads before changing runtime data structures or
   adding bytecode.
5. Add cross-compiler CI for MSVC and MinGW-w64, and verify Windows 10/11
   behavior on actual supported hosts.
