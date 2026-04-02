## Member 4 — Similarity algorithms + Scoring + Report/CLI

- **Input**: Extracted artifacts from both programs:
  - Token k-gram sets + token frequencies
  - AST subtree-hash sets + AST kind counts
  - CFG summaries
  - Structural feature vectors
- **Produces**:
  - Per-metric similarity scores
  - Overall similarity score + risk label
  - User-facing output (text/simple mode + JSON)
- **How it’s used**: This is what you present to the evaluator (final similarity + readable breakdown).

---

## Owned files (full code)

### `include/plagdet/similarity.h`

```cpp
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
```

### `src/plagdet/similarity.cpp`

```cpp
#include "plagdet/similarity.h"

#include <cmath>
#include <sstream>

#include "plagdet/ast.h"
#include "plagdet/util.h"

namespace plagdet {

double jaccard_set(const std::unordered_set<uint64_t>& a, const std::unordered_set<uint64_t>& b) {
  if (a.empty() && b.empty()) return 1.0;
  size_t inter = 0;
  const std::unordered_set<uint64_t>* small = &a;
  const std::unordered_set<uint64_t>* large = &b;
  if (a.size() > b.size()) { small = &b; large = &a; }
  for (auto it = small->begin(); it != small->end(); ++it) {
    if (large->count(*it)) inter++;
  }
  size_t uni = a.size() + b.size() - inter;
  return util::safe_div(static_cast<double>(inter), static_cast<double>(uni));
}

double cosine_counts(const std::unordered_map<std::string, double>& a,
                     const std::unordered_map<std::string, double>& b) {
  double dot = 0.0, na = 0.0, nb = 0.0;
  for (auto it = a.begin(); it != a.end(); ++it) na += it->second * it->second;
  for (auto it = b.begin(); it != b.end(); ++it) nb += it->second * it->second;
  const std::unordered_map<std::string, double>* small = &a;
  const std::unordered_map<std::string, double>* large = &b;
  if (a.size() > b.size()) { small = &b; large = &a; }
  for (auto it = small->begin(); it != small->end(); ++it) {
    auto jt = large->find(it->first);
    if (jt != large->end()) dot += it->second * jt->second;
  }
  double denom = std::sqrt(na) * std::sqrt(nb);
  return (denom == 0.0) ? 0.0 : (dot / denom);
}

std::unordered_set<uint64_t> token_kgram_hashes(const std::vector<Token>& toks, int k) {
  std::unordered_set<uint64_t> hs;
  if (k <= 0) return hs;
  std::vector<std::string> seq;
  seq.reserve(toks.size());
  for (size_t i = 0; i < toks.size(); i++) {
    if (toks[i].kind == TokKind::End) break;
    if (toks[i].text == ",") continue;
    seq.push_back(toks[i].text);
  }
  if (seq.size() < static_cast<size_t>(k)) return hs;
  for (size_t i = 0; i + static_cast<size_t>(k) <= seq.size(); i++) {
    std::ostringstream ss;
    for (int j = 0; j < k; j++) {
      if (j) ss << ' ';
      ss << seq[i + static_cast<size_t>(j)];
    }
    hs.insert(fnv1a64(ss.str()));
  }
  return hs;
}

}  // namespace plagdet
```

---

## Scoring/aggregation code (from `src/plagdet/analyzer.cpp`)

```cpp
SimilarityReport compare(const Analysis& a, const Analysis& b) {
  SimilarityReport r;
  r.token_jaccard_5gram = jaccard_set(a.kgram5, b.kgram5);
  r.token_jaccard_3gram = jaccard_set(a.kgram3, b.kgram3);
  r.token_cosine_bow = cosine_counts(a.tokenFreq, b.tokenFreq);

  r.ast_subtree_jaccard = jaccard_set(a.astHashSet, b.astHashSet);

  std::unordered_map<std::string, double> ak, bk;
  for (auto it = a.astKindCounts.begin(); it != a.astKindCounts.end(); ++it) ak[it->first] = it->second;
  for (auto it = b.astKindCounts.begin(); it != b.astKindCounts.end(); ++it) bk[it->first] = it->second;
  r.ast_kind_cosine = cosine_counts(ak, bk);

  r.cfg_struct_sim = cfg_similarity(a.cfg, b.cfg);
  r.feature_cosine = cosine_counts(a.features, b.features);

  double overall =
      0.14 * r.token_jaccard_5gram +
      0.10 * r.token_jaccard_3gram +
      0.10 * r.token_cosine_bow +
      0.22 * r.ast_subtree_jaccard +
      0.14 * r.ast_kind_cosine +
      0.18 * r.cfg_struct_sim +
      0.12 * r.feature_cosine;
  r.overall = util::clamp01(overall);
  return r;
}

std::string risk_label(double score) {
  if (score >= 0.85) return "very_high";
  if (score >= 0.70) return "high";
  if (score >= 0.50) return "medium";
  if (score >= 0.30) return "low";
  return "very_low";
}
```

---

## CLI/report output (full code)

### `apps/cpp-plagdet/main.cpp`

```cpp
#include <iomanip>
#include <iostream>
#include <string>

#include "plagdet/analyzer.h"

using namespace std;

static void print_usage() {
  cout << "cpp-plagdet: structural plagiarism detector for C/C++\n"
       << "Usage:\n"
       << "  cpp-plagdet <file1.c|cpp> <file2.c|cpp> [--json] [--simple]\n";
}

static void print_json_string(const std::string& s) {
  cout << '"';
  for (size_t i = 0; i < s.size(); i++) {
    char c = s[i];
    if (c == '\\' || c == '"') cout << '\\' << c;
    else if (c == '\n') cout << "\\n";
    else if (c == '\r') cout << "\\r";
    else if (c == '\t') cout << "\\t";
    else cout << c;
  }
  cout << '"';
}

int main(int argc, char** argv) {
  if (argc < 3) { print_usage(); return 2; }
  string f1 = argv[1];
  string f2 = argv[2];
  bool json = false;
  bool simple = false;
  for (int i = 3; i < argc; i++) {
    string a = argv[i];
    if (a == "--json") json = true;
    if (a == "--simple") simple = true;
  }

  plagdet::Analysis a, b;
  try {
    a = plagdet::analyze_file(f1);
    b = plagdet::analyze_file(f2);
  } catch (const std::exception& e) {
    cerr << "Error: " << e.what() << "\n";
    plagdet::free_analysis(a);
    plagdet::free_analysis(b);
    return 1;
  }

  plagdet::SimilarityReport r = plagdet::compare(a, b);

  if (json) {
    cout << "{\n";
    cout << "  \"file1\": "; print_json_string(f1); cout << ",\n";
    cout << "  \"file2\": "; print_json_string(f2); cout << ",\n";
    cout << "  \"similarities\": {\n";
    auto kv = [&](const char* k, double v, bool last) {
      cout << "    "; print_json_string(k); cout << ": " << fixed << setprecision(6) << v;
      cout << (last ? "\n" : ",\n");
    };
    kv("token_jaccard_5gram", r.token_jaccard_5gram, false);
    kv("token_jaccard_3gram", r.token_jaccard_3gram, false);
    kv("token_cosine_bow", r.token_cosine_bow, false);
    kv("ast_subtree_jaccard", r.ast_subtree_jaccard, false);
    kv("ast_kind_cosine", r.ast_kind_cosine, false);
    kv("cfg_struct_sim", r.cfg_struct_sim, false);
    kv("feature_cosine", r.feature_cosine, false);
    kv("overall", r.overall, true);
    cout << "  },\n";
    cout << "  \"risk\": "; print_json_string(plagdet::risk_label(r.overall)); cout << "\n";
    cout << "}\n";
  } else {
    cout << "Files:\n";
    cout << "  A: " << f1 << "\n";
    cout << "  B: " << f2 << "\n\n";

    cout << "Overall similarity: " << fixed << setprecision(1) << (100.0 * r.overall) << "%\n";
    cout << "Risk level: " << plagdet::risk_label(r.overall) << "\n\n";

    if (!simple) {
      cout << "Similarity scores (0..1):\n";
      cout << "  token_jaccard_5gram : " << fixed << setprecision(4) << r.token_jaccard_5gram << "\n";
      cout << "  token_jaccard_3gram : " << fixed << setprecision(4) << r.token_jaccard_3gram << "\n";
      cout << "  token_cosine_bow    : " << fixed << setprecision(4) << r.token_cosine_bow << "\n";
      cout << "  ast_subtree_jaccard : " << fixed << setprecision(4) << r.ast_subtree_jaccard << "\n";
      cout << "  ast_kind_cosine     : " << fixed << setprecision(4) << r.ast_kind_cosine << "\n";
      cout << "  cfg_struct_sim      : " << fixed << setprecision(4) << r.cfg_struct_sim << "\n";
      cout << "  feature_cosine      : " << fixed << setprecision(4) << r.feature_cosine << "\n";
      cout << "\nOverall: " << fixed << setprecision(4) << r.overall
           << "  (risk=" << plagdet::risk_label(r.overall) << ")\n";
    } else {
      auto line = [&](const char* title, double v, const char* meaning) {
        cout << "  - " << title << ": " << fixed << setprecision(2) << v
             << "  -> " << meaning << "\n";
      };
      cout << "Breakdown (simple explanation):\n";
      line("Token sequence overlap (5-gram)", r.token_jaccard_5gram,
           "How similar the token order is (harder to match by chance).");
      line("Token sequence overlap (3-gram)", r.token_jaccard_3gram,
           "Like above, but shorter sequences (more forgiving).");
      line("Token usage similarity (cosine)", r.token_cosine_bow,
           "Same vocabulary/operators frequency, order ignored.");
      line("AST structure overlap (subtrees)", r.ast_subtree_jaccard,
           "Shared code-structure patterns (if/loops/blocks/calls).");
      line("AST node-type similarity (cosine)", r.ast_kind_cosine,
           "Similar counts of constructs (ifs, loops, calls, returns...).");
      line("Control-flow similarity (CFG)", r.cfg_struct_sim,
           "Similar branching/loop flow shape (logic structure).");
      line("Structural feature similarity (cosine)", r.feature_cosine,
           "Overall structural signature similarity (counts + CFG stats).");
      cout << "\nTip for evaluator: higher structural scores (AST/CFG/features) mean logic/structure match,\n"
              "even if text/token-order scores are only medium.\n";
    }
  }

  plagdet::free_analysis(a);
  plagdet::free_analysis(b);
  return 0;
}
```

