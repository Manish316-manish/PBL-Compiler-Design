#pragma once

#include <string>

namespace plagdet {

enum class TokKind {
  Keyword,
  Identifier,
  Number,
  StringLit,
  CharLit,
  Operator,
  Punct,
  End
};

struct Token {
  TokKind kind;
  std::string text;  // original or normalized (depending on stage)
  int line = 1;
  int col = 1;
};

}  // namespace plagdet

