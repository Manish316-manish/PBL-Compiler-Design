#include "plagdet/parser.h"
#include <algorithm>

using namespace std;

namespace plagdet {

Parser::Parser(const vector<Token>& toks) : t_(toks) {}

AstNode* Parser::node(const string& k) {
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
bool Parser::peek_text(const string& s, size_t off) const { return peek(off).text == s; }
bool Parser::at_end() const { return peek_is(TokKind::End); }

const Token& Parser::advance() {
  if (i_ < t_.size()) i_++;
  return peek();
}

bool Parser::match_text(const string& s) {
  if (peek_text(s)) {
    advance();
    return true;
  }
  return false;
}

void Parser::err_here(const string& msg) {
  ParseError e;
  e.msg = msg;
  e.line = peek().line;
  e.col = peek().col;
  errors_.push_back(e);
}

const vector<ParseError>& Parser::errors() const { return errors_; }

void Parser::skip_balanced(const string& open, const string& close) {
  if (!match_text(open)) return;
  int depth = 1;
  while (!at_end() && depth > 0) {
    if (match_text(open)) {
      depth++;
      continue;
    }
    if (match_text(close)) {
      depth--;
      continue;
    }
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
        if (t_[k].text == "(")
          depth++;
        else if (t_[k].text == ")") {
          depth--;
          if (depth == 0) break;
        }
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
    if (looks_like_function_def())
      root->children.push_back(parse_function_def());
    else
      root->children.push_back(parse_toplevel_stmt_like());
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

  if (peek().kind == TokKind::Identifier) {
    fn->children.push_back(node("name"));
    advance();
  }

  AstNode* params = node("params");
  skip_balanced("(", ")");
  fn->children.push_back(params);

  if (match_text("{"))
    fn->children.push_back(parse_block_after_open());
  else
    err_here("Expected '{' after function signature");

  return fn;
}

AstNode* Parser::parse_toplevel_stmt_like() {
  AstNode* n = node("toplevel");
  while (!at_end()) {
    if (match_text(";")) break;
    if (peek_text("{")) {
      advance();
      n->children.push_back(parse_block_after_open());
      break;
    }
    if (peek_text("}")) {
      advance();
      break;
    }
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
    const string& kw = peek().text;
    if (kw == "if") return parse_if();
    if (kw == "for") return parse_for();
    if (kw == "while") return parse_while();
    if (kw == "do") return parse_do_while();
    if (kw == "switch") return parse_switch();
    if (kw == "return") return parse_return();
    if (kw == "break") {
      count_break++;
      advance();
      match_text(";");
      return node("break");
    }
    if (kw == "continue") {
      count_continue++;
      advance();
      match_text(";");
      return node("continue");
    }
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

AstNode* Parser::parse_expr_until(const string& end1, const string& end2, const string& end3) {
  AstNode* e = node("expr");
  int par = 0, br = 0, sq = 0;
  while (!at_end()) {
    if (par == 0 && br == 0 && sq == 0) {
      if (!end1.empty() && peek_text(end1)) break;
      if (!end2.empty() && peek_text(end2)) break;
      if (!end3.empty() && peek_text(end3)) break;
    }
    const Token& t = peek();
    if (t.text == "(")
      par++;
    else if (t.text == ")")
      par = max(0, par - 1);
    else if (t.text == "{")
      br++;
    else if (t.text == "}")
      br = max(0, br - 1);
    else if (t.text == "[")
      sq++;
    else if (t.text == "]")
      sq = max(0, sq - 1);

    if (t.kind == TokKind::Identifier && peek_text("(", 1)) {
      count_func_calls++;
      e->children.push_back(node("call"));
    } else if (t.kind == TokKind::Operator) {
      const string& op = t.text;
      if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") count_arith_ops++;
      if (op == "&&" || op == "||" || op == "!") count_logic_ops++;
      if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") count_comp_ops++;
    }

    advance();
  }
  return e;
}

}  // namespace plagdet
