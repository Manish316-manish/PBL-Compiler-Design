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

