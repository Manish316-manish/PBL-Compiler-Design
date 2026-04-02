#include "plagdet/lexer.h"

#include <cctype>
#include <unordered_set>

#include "plagdet/util.h"

using namespace std;

namespace plagdet {

static const unordered_set<string> kKeywords = {
    "auto", "break", "case", "char", "const", "continue", "default", "do", "double", "else", "enum", "extern",
    "float", "for", "goto", "if", "inline", "int", "long", "register", "restrict", "return", "short", "signed",
    "sizeof", "static", "struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while",
    "class", "namespace", "template", "typename", "public", "private", "protected", "virtual", "override",
    "using", "new", "delete", "try", "catch", "throw", "this", "operator", "friend", "bool", "true", "false",
    "nullptr", "static_cast", "reinterpret_cast", "const_cast", "dynamic_cast", "case", "default"};

static inline bool is_ident_start(char c) {
  return isalpha(static_cast<unsigned char>(c)) || c == '_';
}
static inline bool is_ident_part(char c) {
  return isalnum(static_cast<unsigned char>(c)) || c == '_';
}

string strip_comments(const string& src) {
  string out;
  out.reserve(src.size());
  enum class State { Normal, Slash, LineComment, BlockComment, BlockStar, String, Char, EscInString, EscInChar };
  State st = State::Normal;
  for (size_t i = 0; i < src.size(); i++) {
    char c = src[i];
    switch (st) {
      case State::Normal:
        if (c == '/')
          st = State::Slash;
        else if (c == '"') {
          out.push_back(c);
          st = State::String;
        } else if (c == '\'') {
          out.push_back(c);
          st = State::Char;
        } else
          out.push_back(c);
        break;
      case State::Slash:
        if (c == '/') {
          out.push_back(' ');
          st = State::LineComment;
        } else if (c == '*') {
          out.push_back(' ');
          st = State::BlockComment;
        } else {
          out.push_back('/');
          out.push_back(c);
          st = State::Normal;
        }
        break;
      case State::LineComment:
        if (c == '\n') {
          out.push_back('\n');
          st = State::Normal;
        } else
          out.push_back(' ');
        break;
      case State::BlockComment:
        if (c == '*') st = State::BlockStar;
        if (c == '\n')
          out.push_back('\n');
        else
          out.push_back(' ');
        break;
      case State::BlockStar:
        if (c == '/')
          st = State::Normal;
        else if (c == '*')
          st = State::BlockStar;
        else
          st = State::BlockComment;
        if (c == '\n')
          out.push_back('\n');
        else
          out.push_back(' ');
        break;
      case State::String:
        out.push_back(c);
        if (c == '\\')
          st = State::EscInString;
        else if (c == '"')
          st = State::Normal;
        break;
      case State::EscInString:
        out.push_back(c);
        st = State::String;
        break;
      case State::Char:
        out.push_back(c);
        if (c == '\\')
          st = State::EscInChar;
        else if (c == '\'')
          st = State::Normal;
        break;
      case State::EscInChar:
        out.push_back(c);
        st = State::Char;
        break;
    }
  }
  if (st == State::Slash) out.push_back('/');
  return out;
}

vector<Token> lex(const string& src) {
  vector<Token> toks;
  int line = 1, col = 1;
  auto push = [&](TokKind k, const string& t, int l, int c) {
    Token tok;
    tok.kind = k;
    tok.text = t;
    tok.line = l;
    tok.col = c;
    toks.push_back(tok);
  };

  const unordered_set<string> two_ops = {
      "==", "!=", ">=", "<=", "&&", "||", "++", "--", "->", "<<", ">>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
      "::"};
  const unordered_set<string> three_ops = {"<<=", ">>="};

  for (size_t i = 0; i < src.size();) {
    char c = src[i];
    if (c == '\r') {
      i++;
      continue;
    }
    if (c == '\n') {
      i++;
      line++;
      col = 1;
      continue;
    }
    if (isspace(static_cast<unsigned char>(c))) {
      i++;
      col++;
      continue;
    }

    int l0 = line, c0 = col;

    if (is_ident_start(c)) {
      size_t j = i + 1;
      while (j < src.size() && is_ident_part(src[j])) j++;
      string w = src.substr(i, j - i);
      string wl = util::to_lower(w);
      if (kKeywords.count(wl))
        push(TokKind::Keyword, wl, l0, c0);
      else
        push(TokKind::Identifier, w, l0, c0);
      col += static_cast<int>(j - i);
      i = j;
      continue;
    }

    if (isdigit(static_cast<unsigned char>(c))) {
      size_t j = i + 1;
      bool seen_dot = false;
      while (j < src.size()) {
        char d = src[j];
        if (isdigit(static_cast<unsigned char>(d))) {
          j++;
          continue;
        }
        if (d == '.' && !seen_dot) {
          seen_dot = true;
          j++;
          continue;
        }
        if (d == 'e' || d == 'E') {
          j++;
          if (j < src.size() && (src[j] == '+' || src[j] == '-')) j++;
          continue;
        }
        if (isalpha(static_cast<unsigned char>(d)) || d == '_') {
          j++;
          continue;
        }  // suffix
        break;
      }
      push(TokKind::Number, src.substr(i, j - i), l0, c0);
      col += static_cast<int>(j - i);
      i = j;
      continue;
    }

    if (c == '"') {
      size_t j = i + 1;
      while (j < src.size()) {
        char d = src[j];
        if (d == '\\') {
          j += (j + 1 < src.size()) ? 2 : 1;
          continue;
        }
        if (d == '"') {
          j++;
          break;
        }
        if (d == '\n') break;
        j++;
      }
      push(TokKind::StringLit, "\"\"", l0, c0);
      col += static_cast<int>(j - i);
      i = j;
      continue;
    }

    if (c == '\'') {
      size_t j = i + 1;
      while (j < src.size()) {
        char d = src[j];
        if (d == '\\') {
          j += (j + 1 < src.size()) ? 2 : 1;
          continue;
        }
        if (d == '\'') {
          j++;
          break;
        }
        if (d == '\n') break;
        j++;
      }
      push(TokKind::CharLit, "'c'", l0, c0);
      col += static_cast<int>(j - i);
      i = j;
      continue;
    }

    string op;
    if (i + 2 < src.size()) {
      string t3 = src.substr(i, 3);
      if (three_ops.count(t3)) op = t3;
    }
    if (op.empty() && i + 1 < src.size()) {
      string t2 = src.substr(i, 2);
      if (two_ops.count(t2)) op = t2;
    }
    if (op.empty()) op = string(1, c);

    TokKind k = TokKind::Operator;
    if (op.size() == 1) {
      char p = op[0];
      string punct = "(){},;[]";
      if (punct.find(p) != string::npos) k = TokKind::Punct;
      if (p == '#') k = TokKind::Punct;
    }

    push(k, op, l0, c0);
    i += op.size();
    col += static_cast<int>(op.size());
  }
  push(TokKind::End, "<eof>", line, col);
  return toks;
}

}  // namespace plagdet
