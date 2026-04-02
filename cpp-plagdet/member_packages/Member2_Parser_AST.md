## Member 2 — Parsing + AST generation

- **Input**: Normalized tokens (`norm_tokens`)
- **Produces**:
  - AST skeleton (`AstNode*`) with kinds like `if`, `for`, `while`, `switch`, `block`, `stmt`, `call`, etc.
  - AST utilities: depth, kind counts, subtree hashing (structural fingerprint)
- **Next stage uses it**: CFG summarization and structural feature extraction walk the AST.

---

## Owned files (full code)

### `include/plagdet/ast.h`

```cpp
#pragma once

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace plagdet {

struct AstNode {
  std::string kind;
  std::vector<AstNode*> children;
  ~AstNode();
};

int ast_depth(const AstNode* n);

void ast_collect_kinds(const AstNode* n, std::unordered_map<std::string, int>& counts);

// Subtree hashing: returns hash of n, and appends all subtree hashes into multiset_out.
uint64_t ast_subtree_hash(const AstNode* n, std::vector<uint64_t>& multiset_out);

uint64_t fnv1a64(const std::string& s);

}  // namespace plagdet
```

### `src/plagdet/ast.cpp`

```cpp
#include "plagdet/ast.h"

#include <algorithm>
#include <cstdint>

namespace plagdet {

AstNode::~AstNode() {
  for (size_t i = 0; i < children.size(); i++) delete children[i];
}

int ast_depth(const AstNode* n) {
  if (!n) return 0;
  int best = 1;
  for (size_t i = 0; i < n->children.size(); i++) best = std::max(best, 1 + ast_depth(n->children[i]));
  return best;
}

void ast_collect_kinds(const AstNode* n, std::unordered_map<std::string, int>& counts) {
  if (!n) return;
  counts[n->kind]++;
  for (size_t i = 0; i < n->children.size(); i++) ast_collect_kinds(n->children[i], counts);
}

uint64_t fnv1a64(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < s.size(); i++) {
    h ^= static_cast<unsigned char>(s[i]);
    h *= 1099511628211ull;
  }
  return h;
}

static uint64_t hash_combine(uint64_t a, uint64_t b) {
  a ^= b + 0x9e3779b97f4a7c15ull + (a << 6) + (a >> 2);
  return a;
}

uint64_t ast_subtree_hash(const AstNode* n, std::vector<uint64_t>& multiset_out) {
  if (!n) return 0;
  uint64_t h = fnv1a64(n->kind);
  for (size_t i = 0; i < n->children.size(); i++) {
    uint64_t ch = ast_subtree_hash(n->children[i], multiset_out);
    h = hash_combine(h, ch);
  }
  multiset_out.push_back(h);
  return h;
}

}  // namespace plagdet
```

### `include/plagdet/parser.h`

```cpp
#pragma once

#include <string>
#include <vector>

#include "plagdet/ast.h"
#include "plagdet/token.h"

namespace plagdet {

struct ParseError {
  std::string msg;
  int line = 1;
  int col = 1;
};

// A simplified structural parser that builds an AST "skeleton" capturing control flow structure.
class Parser {
 public:
  explicit Parser(const std::vector<Token>& toks);

  AstNode* parse_translation_unit();
  const std::vector<ParseError>& errors() const;

  int count_if = 0;
  int count_switch = 0;
  int count_loops = 0;
  int count_func_defs = 0;
  int count_func_calls = 0;
  int count_returns = 0;
  int count_break = 0;
  int count_continue = 0;
  int count_arith_ops = 0;
  int count_logic_ops = 0;
  int count_comp_ops = 0;

 private:
  const std::vector<Token>& t_;
  size_t i_ = 0;
  std::vector<ParseError> errors_;

  AstNode* node(const std::string& k);

  const Token& peek(size_t off = 0) const;
  bool peek_is(TokKind k, size_t off = 0) const;
  bool peek_text(const std::string& s, size_t off = 0) const;
  bool at_end() const;
  const Token& advance();
  bool match_text(const std::string& s);

  void err_here(const std::string& msg);
  void skip_balanced(const std::string& open, const std::string& close);
  bool looks_like_function_def();

  AstNode* parse_function_def();
  AstNode* parse_toplevel_stmt_like();
  AstNode* parse_block_after_open();
  AstNode* parse_stmt();

  AstNode* parse_if();
  AstNode* parse_for();
  AstNode* parse_while();
  AstNode* parse_do_while();
  AstNode* parse_switch();
  AstNode* parse_return();

  AstNode* parse_expr_until(const std::string& end1,
                            const std::string& end2 = "",
                            const std::string& end3 = "");
};

}  // namespace plagdet
```

### `src/plagdet/parser.cpp`

```cpp
#include "plagdet/parser.h"

#include <algorithm>
#include <sstream>

namespace plagdet {

Parser::Parser(const std::vector<Token>& toks) : t_(toks) {}

AstNode* Parser::node(const std::string& k) {
  AstNode* n = new AstNode();
  n->kind = k;
  return n;
}

const Token& Parser::peek(size_t off) const {
  size_t j = i_ + off;
  if (j >= t_.size()) return t_.back();
  return t_[j];
}
bool Parser::peek_is(TokKind k, size_t off) const { return peek(off).kind == k; }
bool Parser::peek_text(const std::string& s, size_t off) const { return peek(off).text == s; }
bool Parser::at_end() const { return peek_is(TokKind::End); }

const Token& Parser::advance() {
  if (i_ < t_.size()) i_++;
  return peek();
}

bool Parser::match_text(const std::string& s) {
  if (peek_text(s)) { advance(); return true; }
  return false;
}

void Parser::err_here(const std::string& msg) {
  ParseError e;
  e.msg = msg;
  e.line = peek().line;
  e.col = peek().col;
  errors_.push_back(e);
}

const std::vector<ParseError>& Parser::errors() const { return errors_; }

void Parser::skip_balanced(const std::string& open, const std::string& close) {
  if (!match_text(open)) return;
  int depth = 1;
  while (!at_end() && depth > 0) {
    if (match_text(open)) { depth++; continue; }
    if (match_text(close)) { depth--; continue; }
    advance();
  }
}

bool Parser::looks_like_function_def() {
  size_t j = i_;
  int max_scan = 64;
  while (j < t_.size() && max_scan-- > 0) {
    if (t_[j].kind == TokKind::Identifier && j + 1 < t_.size() && t_[j + 1].text == "(") {
      size_t k = j + 1;
      int depth = 0;
      while (k < t_.size()) {
        if (t_[k].text == "(") depth++;
        else if (t_[k].text == ")") { depth--; if (depth == 0) break; }
        k++;
      }
      if (k + 1 < t_.size() && t_[k + 1].text == "{") return true;
      return false;
    }
    if (t_[j].text == ";") return false;
    j++;
  }
  return false;
}

AstNode* Parser::parse_translation_unit() {
  AstNode* root = node("tu");
  while (!peek_is(TokKind::End)) {
    if (looks_like_function_def()) root->children.push_back(parse_function_def());
    else root->children.push_back(parse_toplevel_stmt_like());
  }
  return root;
}

AstNode* Parser::parse_function_def() {
  count_func_defs++;
  AstNode* fn = node("func_def");

  while (!at_end()) {
    if (peek().kind == TokKind::Identifier && peek(1).text == "(") break;
    if (peek().text == "(") break;
    fn->children.push_back(node("type_tok"));
    advance();
  }

  if (peek().kind == TokKind::Identifier) { fn->children.push_back(node("name")); advance(); }

  AstNode* params = node("params");
  skip_balanced("(", ")");
  fn->children.push_back(params);

  if (match_text("{")) fn->children.push_back(parse_block_after_open());
  else err_here("Expected '{' after function signature");

  return fn;
}

AstNode* Parser::parse_toplevel_stmt_like() {
  AstNode* n = node("toplevel");
  while (!at_end()) {
    if (match_text(";")) break;
    if (peek_text("{")) { advance(); n->children.push_back(parse_block_after_open()); break; }
    if (peek_text("}")) { advance(); break; }
    advance();
  }
  return n;
}

AstNode* Parser::parse_block_after_open() {
  AstNode* b = node("block");
  while (!at_end() && !match_text("}")) b->children.push_back(parse_stmt());
  return b;
}

AstNode* Parser::parse_stmt() {
  if (peek().kind == TokKind::Keyword) {
    const std::string& kw = peek().text;
    if (kw == "if") return parse_if();
    if (kw == "for") return parse_for();
    if (kw == "while") return parse_while();
    if (kw == "do") return parse_do_while();
    if (kw == "switch") return parse_switch();
    if (kw == "return") return parse_return();
    if (kw == "break") { count_break++; advance(); match_text(";"); return node("break"); }
    if (kw == "continue") { count_continue++; advance(); match_text(";"); return node("continue"); }
  }
  if (match_text("{")) return parse_block_after_open();

  AstNode* s = node("stmt");
  s->children.push_back(parse_expr_until(";", "{", "}"));
  match_text(";");
  return s;
}

AstNode* Parser::parse_if() {
  count_if++;
  AstNode* n = node("if");
  advance();
  skip_balanced("(", ")");
  n->children.push_back(parse_stmt());
  if (peek().kind == TokKind::Keyword && peek().text == "else") {
    advance();
    n->children.push_back(node("else"));
    n->children.push_back(parse_stmt());
  }
  return n;
}

AstNode* Parser::parse_for() {
  count_loops++;
  AstNode* n = node("for");
  advance();
  skip_balanced("(", ")");
  n->children.push_back(parse_stmt());
  return n;
}

AstNode* Parser::parse_while() {
  count_loops++;
  AstNode* n = node("while");
  advance();
  skip_balanced("(", ")");
  n->children.push_back(parse_stmt());
  return n;
}

AstNode* Parser::parse_do_while() {
  count_loops++;
  AstNode* n = node("do_while");
  advance();
  n->children.push_back(parse_stmt());
  if (peek().kind == TokKind::Keyword && peek().text == "while") {
    advance();
    skip_balanced("(", ")");
    match_text(";");
  } else {
    err_here("Expected 'while' after 'do' body");
  }
  return n;
}

AstNode* Parser::parse_switch() {
  count_switch++;
  AstNode* n = node("switch");
  advance();
  skip_balanced("(", ")");
  if (match_text("{")) {
    AstNode* body = node("switch_body");
    while (!at_end() && !match_text("}")) {
      if (peek().kind == TokKind::Keyword && (peek().text == "case" || peek().text == "default")) {
        AstNode* lab = node(peek().text);
        advance();
        while (!at_end() && !match_text(":")) advance();
        body->children.push_back(lab);
        continue;
      }
      body->children.push_back(parse_stmt());
    }
    n->children.push_back(body);
  } else {
    n->children.push_back(parse_stmt());
  }
  return n;
}

AstNode* Parser::parse_return() {
  count_returns++;
  AstNode* n = node("return");
  advance();
  n->children.push_back(parse_expr_until(";", "}"));
  match_text(";");
  return n;
}

AstNode* Parser::parse_expr_until(const std::string& end1, const std::string& end2, const std::string& end3) {
  AstNode* e = node("expr");
  int par = 0, br = 0, sq = 0;
  while (!at_end()) {
    if (par == 0 && br == 0 && sq == 0) {
      if (!end1.empty() && peek_text(end1)) break;
      if (!end2.empty() && peek_text(end2)) break;
      if (!end3.empty() && peek_text(end3)) break;
    }
    const Token& t = peek();
    if (t.text == "(") par++;
    else if (t.text == ")") par = std::max(0, par - 1);
    else if (t.text == "{") br++;
    else if (t.text == "}") br = std::max(0, br - 1);
    else if (t.text == "[") sq++;
    else if (t.text == "]") sq = std::max(0, sq - 1);

    if (t.kind == TokKind::Identifier && peek_text("(", 1)) {
      count_func_calls++;
      e->children.push_back(node("call"));
    } else if (t.kind == TokKind::Operator) {
      const std::string& op = t.text;
      if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") count_arith_ops++;
      if (op == "&&" || op == "||" || op == "!") count_logic_ops++;
      if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") count_comp_ops++;
    }

    advance();
  }
  return e;
}

}  // namespace plagdet
```

