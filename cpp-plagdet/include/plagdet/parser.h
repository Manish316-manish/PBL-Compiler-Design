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

