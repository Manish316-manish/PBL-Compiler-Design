#include "plagdet/similarity.h"

#include <cmath>
#include <sstream>

#include "plagdet/ast.h"
#include "plagdet/util.h"

using namespace std;

namespace plagdet {

double jaccard_set(const unordered_set<uint64_t>& a, const unordered_set<uint64_t>& b) {
  if (a.empty() && b.empty()) return 1.0;
  size_t inter = 0;
  const unordered_set<uint64_t>* small = &a;
  const unordered_set<uint64_t>* large = &b;
  if (a.size() > b.size()) {
    small = &b;
    large = &a;
  }
  for (auto it = small->begin(); it != small->end(); ++it) {
    if (large->count(*it)) inter++;
  }
  size_t uni = a.size() + b.size() - inter;
  return util::safe_div(static_cast<double>(inter), static_cast<double>(uni));
}

double cosine_counts(const unordered_map<string, double>& a, const unordered_map<string, double>& b) {
  double dot = 0.0, na = 0.0, nb = 0.0;
  for (auto it = a.begin(); it != a.end(); ++it) na += it->second * it->second;
  for (auto it = b.begin(); it != b.end(); ++it) nb += it->second * it->second;
  const unordered_map<string, double>* small = &a;
  const unordered_map<string, double>* large = &b;
  if (a.size() > b.size()) {
    small = &b;
    large = &a;
  }
  for (auto it = small->begin(); it != small->end(); ++it) {
    auto jt = large->find(it->first);
    if (jt != large->end()) dot += it->second * jt->second;
  }
  double denom = sqrt(na) * sqrt(nb);
  return (denom == 0.0) ? 0.0 : (dot / denom);
}

unordered_set<uint64_t> token_kgram_hashes(const vector<Token>& toks, int k) {
  unordered_set<uint64_t> hs;
  if (k <= 0) return hs;
  vector<string> seq;
  seq.reserve(toks.size());
  for (size_t i = 0; i < toks.size(); i++) {
    if (toks[i].kind == TokKind::End) break;
    if (toks[i].text == ",") continue;
    seq.push_back(toks[i].text);
  }
  if (seq.size() < static_cast<size_t>(k)) return hs;
  for (size_t i = 0; i + static_cast<size_t>(k) <= seq.size(); i++) {
    ostringstream ss;
    for (int j = 0; j < k; j++) {
      if (j) ss << ' ';
      ss << seq[i + static_cast<size_t>(j)];
    }
    hs.insert(fnv1a64(ss.str()));
  }
  return hs;
}

}  // namespace plagdet
