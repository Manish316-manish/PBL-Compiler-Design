## Member 3 — CFG construction + Structural feature extraction

- **Input**: AST skeleton (`AstNode* ast`)
- **Produces**:
  - CFG summary (`CfgSummary`: nodes/edges/branches/loop-backs/out-degree histogram)
  - Structural feature vector (counts of loops/ifs/calls/returns + CFG stats + AST depth + AST-kind counts)
- **Next stage uses it**: Similarity stage compares CFG summaries + feature vectors to score similarity.

---

## Owned files (full code)

### `include/plagdet/cfg.h`

```cpp
#pragma once

#include <cstdint>
#include <vector>

#include "plagdet/ast.h"

namespace plagdet {

struct CfgSummary {
  int nodes = 0;
  int edges = 0;
  int branch_nodes = 0;
  int loop_back_edges = 0;
  std::vector<int> outdeg_hist;
  uint64_t wl_hash = 0;
};

CfgSummary cfg_summarize(const AstNode* root);

double cfg_similarity(const CfgSummary& a, const CfgSummary& b);

}  // namespace plagdet
```

### `src/plagdet/cfg.cpp`

```cpp
#include "plagdet/cfg.h"

#include <algorithm>

#include "plagdet/util.h"

namespace plagdet {

static void cfg_add_hist(std::vector<int>& hist, int deg) {
  if (deg < 0) return;
  if (static_cast<size_t>(deg) >= hist.size()) hist.resize(static_cast<size_t>(deg) + 1, 0);
  hist[static_cast<size_t>(deg)]++;
}

static uint64_t hash_combine(uint64_t a, uint64_t b) {
  a ^= b + 0x9e3779b97f4a7c15ull + (a << 6) + (a >> 2);
  return a;
}

CfgSummary cfg_summarize(const AstNode* root) {
  CfgSummary s;

  struct Walk {
    static void visit(const AstNode* n, CfgSummary& s) {
      if (!n) return;
      if (n->kind == "block") {
        int stmts = 0;
        for (size_t i = 0; i < n->children.size(); i++) {
          if (!n->children[i]) continue;
          stmts++;
          visit(n->children[i], s);
        }
        if (stmts > 1) s.edges += (stmts - 1);
        return;
      }

      bool is_stmt_node = (n->kind == "if" || n->kind == "for" || n->kind == "while" || n->kind == "do_while" ||
                           n->kind == "switch" || n->kind == "stmt" || n->kind == "return" || n->kind == "break" ||
                           n->kind == "continue" || n->kind == "func_def");
      if (is_stmt_node) s.nodes++;

      if (n->kind == "if") {
        s.edges += 2;
        s.branch_nodes++;
        cfg_add_hist(s.outdeg_hist, 2);
      } else if (n->kind == "switch") {
        int labels = 0;
        for (size_t i = 0; i < n->children.size(); i++) {
          if (n->children[i] && n->children[i]->kind == "switch_body") {
            for (size_t j = 0; j < n->children[i]->children.size(); j++) {
              if (!n->children[i]->children[j]) continue;
              const std::string& k = n->children[i]->children[j]->kind;
              if (k == "case" || k == "default") labels++;
            }
          }
        }
        int outdeg = std::max(2, labels);
        s.edges += outdeg;
        if (outdeg > 1) s.branch_nodes++;
        cfg_add_hist(s.outdeg_hist, outdeg);
      } else if (n->kind == "for" || n->kind == "while" || n->kind == "do_while") {
        s.edges += 2;
        s.branch_nodes++;
        s.loop_back_edges++;
        cfg_add_hist(s.outdeg_hist, 2);
      } else if (is_stmt_node) {
        cfg_add_hist(s.outdeg_hist, 1);
      }

      for (size_t i = 0; i < n->children.size(); i++) visit(n->children[i], s);
    }
  };

  Walk::visit(root, s);

  uint64_t h = 0;
  h = hash_combine(h, static_cast<uint64_t>(s.nodes));
  h = hash_combine(h, static_cast<uint64_t>(s.edges));
  h = hash_combine(h, static_cast<uint64_t>(s.branch_nodes));
  h = hash_combine(h, static_cast<uint64_t>(s.loop_back_edges));
  for (size_t i = 0; i < s.outdeg_hist.size(); i++) {
    if (s.outdeg_hist[i] == 0) continue;
    h = hash_combine(h, static_cast<uint64_t>(i * 1315423911u) ^ static_cast<uint64_t>(s.outdeg_hist[i]));
  }
  s.wl_hash = h;
  return s;
}

double cfg_similarity(const CfgSummary& a, const CfgSummary& b) {
  double nodes = 1.0 - util::safe_div(std::abs(a.nodes - b.nodes), std::max(1, std::max(a.nodes, b.nodes)));
  double edges = 1.0 - util::safe_div(std::abs(a.edges - b.edges), std::max(1, std::max(a.edges, b.edges)));
  double branches =
      1.0 - util::safe_div(std::abs(a.branch_nodes - b.branch_nodes), std::max(1, std::max(a.branch_nodes, b.branch_nodes)));
  double backs =
      1.0 - util::safe_div(std::abs(a.loop_back_edges - b.loop_back_edges), std::max(1, std::max(a.loop_back_edges, b.loop_back_edges)));

  size_t m = std::max(a.outdeg_hist.size(), b.outdeg_hist.size());
  double l1 = 0.0, tot = 0.0;
  for (size_t i = 0; i < m; i++) {
    int va = (i < a.outdeg_hist.size()) ? a.outdeg_hist[i] : 0;
    int vb = (i < b.outdeg_hist.size()) ? b.outdeg_hist[i] : 0;
    l1 += std::abs(va - vb);
    tot += (va + vb);
  }
  double hist = (tot == 0.0) ? 1.0 : (1.0 - (l1 / tot));

  double hash_bonus = (a.wl_hash == b.wl_hash) ? 0.05 : 0.0;
  double base = 0.28 * nodes + 0.28 * edges + 0.18 * branches + 0.16 * backs + 0.10 * hist;
  return util::clamp01(base + hash_bonus);
}

}  // namespace plagdet
```

---

## Feature extraction code (from `src/plagdet/analyzer.cpp`)

This is the exact feature-vector builder used for comparison.

```cpp
static std::unordered_map<std::string, double> feature_vector_from_parser(const Parser& p,
                                                                          int astDepth,
                                                                          const CfgSummary& cfg,
                                                                          const std::unordered_map<std::string, int>& astKinds) {
  std::unordered_map<std::string, double> f;
  f["loops"] = p.count_loops;
  f["ifs"] = p.count_if;
  f["switches"] = p.count_switch;
  f["func_defs"] = p.count_func_defs;
  f["func_calls"] = p.count_func_calls;
  f["returns"] = p.count_returns;
  f["breaks"] = p.count_break;
  f["continues"] = p.count_continue;
  f["arith_ops"] = p.count_arith_ops;
  f["logic_ops"] = p.count_logic_ops;
  f["comp_ops"] = p.count_comp_ops;
  f["ast_depth"] = astDepth;
  f["cfg_nodes"] = cfg.nodes;
  f["cfg_edges"] = cfg.edges;
  f["cfg_branch_nodes"] = cfg.branch_nodes;
  f["cfg_loop_back_edges"] = cfg.loop_back_edges;
  for (auto it = astKinds.begin(); it != astKinds.end(); ++it) f["ast_kind_" + it->first] = it->second;
  return f;
}
```

