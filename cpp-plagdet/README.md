# C++ Code Plagiarism Detection (Compiler-Style)

This is a small **C/C++ plagiarism detection** prototype that compares two source files using **compiler design concepts** rather than raw text.

It performs:

- **Lexical analysis**: tokenization + comment stripping
- **Code normalization**: identifier/literal canonicalization (variable renaming resistant)
- **AST skeleton**: a simplified structural parse (if/loops/switch/blocks/calls)
- **CFG approximation**: basic-block/branch/loop flow summary
- **Feature extraction**: loops, conditionals, calls, AST depth, operator counts, CFG stats
- **Similarity calculation**: token \(k\)-gram Jaccard, AST subtree Jaccard, CFG structure similarity, cosine similarity on feature vectors

## Build (Windows / MinGW g++)

From `E:\cpp-plagdet`:

```powershell
.\build.ps1
```

Or compile manually:

```powershell
g++ -std=c++11 -O2 -I .\include -o cpp-plagdet.exe `
  .\apps\cpp-plagdet\main.cpp `
  .\src\plagdet\ast.cpp `
  .\src\plagdet\lexer.cpp `
  .\src\plagdet\normalize.cpp `
  .\src\plagdet\parser.cpp `
  .\src\plagdet\cfg.cpp `
  .\src\plagdet\similarity.cpp `
  .\src\plagdet\analyzer.cpp
```

## Build with CMake (optional)

```powershell
cmake -S . -B build
cmake --build build
```

## Run

```powershell
.\cpp-plagdet.exe .\samples\a.c .\samples\b.c
```

JSON output:

```powershell
.\cpp-plagdet.exe .\samples\a.c .\samples\b.c --json
```

## Project layout

- `include/plagdet/`: reusable headers (lexer, parser, cfg, similarity, analyzer)
- `src/plagdet/`: implementations
- `apps/cpp-plagdet/`: CLI entrypoint
- `samples/`: example input programs

## Notes / Limitations

- This is **not a full C++ compiler** (the AST is a robust “skeleton” parser aimed at typical student submissions).
- For production-level accuracy, replace the simplified parser with a real frontend (e.g., Clang AST / Tree-sitter) and build a precise CFG.

