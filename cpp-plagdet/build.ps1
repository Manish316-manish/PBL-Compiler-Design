param(
  [string]$Out = "cpp-plagdet.exe"
)

$ErrorActionPreference = "Stop"

Write-Host "Building $Out ..."
g++ -std=c++11 -O2 -I .\include -o $Out `
  .\apps\cpp-plagdet\main.cpp `
  .\src\plagdet\ast.cpp `
  .\src\plagdet\lexer.cpp `
  .\src\plagdet\normalize.cpp `
  .\src\plagdet\parser.cpp `
  .\src\plagdet\cfg.cpp `
  .\src\plagdet\similarity.cpp `
  .\src\plagdet\analyzer.cpp
Write-Host "Done."

