#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "plagdet/token.h"

namespace plagdet {

double jaccard_set(const std::unordered_set<uint64_t>& a, const std::unordered_set<uint64_t>& b);

double cosine_counts(const std::unordered_map<std::string, double>& a,
                     const std::unordered_map<std::string, double>& b);

std::unordered_set<uint64_t> token_kgram_hashes(const std::vector<Token>& toks, int k);

}  // namespace plagdet

