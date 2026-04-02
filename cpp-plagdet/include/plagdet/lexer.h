#pragma once

#include <string>
#include <vector>

#include "plagdet/token.h"

namespace plagdet {

// Remove // and /* */ comments (preserves newlines).
std::string strip_comments(const std::string& src);

// Tokenize (C/C++-ish) source code.
std::vector<Token> lex(const std::string& src);

}  // namespace plagdet

