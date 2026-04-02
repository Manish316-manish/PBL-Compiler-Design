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

