#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "plagdet/token.h"

namespace plagdet {

struct NormalizationResult {
  std::vector<Token> tokens;
  std::unordered_map<std::string, std::string> ident_map;
};

// Canonicalize identifiers (ID1/ID2/...) and literals (NUM/STR/CHR).
NormalizationResult normalize(const std::vector<Token>& in);

}  // namespace plagdet

