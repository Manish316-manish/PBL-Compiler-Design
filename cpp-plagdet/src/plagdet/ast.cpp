#include "plagdet/ast.h"

#include <algorithm>
#include <cstdint>

using namespace std;

namespace plagdet {

AstNode::~AstNode() {
  for (size_t i = 0; i < children.size(); i++) delete children[i];
}

int ast_depth(const AstNode* n) {
  if (!n) return 0;
  int best = 1;
  for (size_t i = 0; i < n->children.size(); i++) best = max(best, 1 + ast_depth(n->children[i]));
  return best;
}

void ast_collect_kinds(const AstNode* n, unordered_map<string, int>& counts) {
  if (!n) return;
  counts[n->kind]++;
  for (size_t i = 0; i < n->children.size(); i++) ast_collect_kinds(n->children[i], counts);
}

uint64_t fnv1a64(const string& s) {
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

uint64_t ast_subtree_hash(const AstNode* n, vector<uint64_t>& multiset_out) {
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
