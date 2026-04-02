#pragma once

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "plagdet/ast.h"
#include "plagdet/cfg.h"
#include "plagdet/parser.h"
#include "plagdet/token.h"

namespace plagdet {

struct Analysis {
  std::string path;
  std::string stripped;
  std::vector<Token> raw_tokens;
  std::vector<Token> norm_tokens;

  AstNode* ast = nullptr;
  Parser* parser = nullptr;

  int astDepth = 0;
  std::vector<uint64_t> astSubtreeHashes;
  std::unordered_set<uint64_t> astHashSet;

  CfgSummary cfg;

  std::unordered_map<std::string, int> astKindCounts;
  std::unordered_map<std::string, double> features;

  std::unordered_set<uint64_t> kgram5;
  std::unordered_set<uint64_t> kgram3;
  std::unordered_map<std::string, double> tokenFreq;
};

Analysis analyze_file(const std::string& path);
void free_analysis(Analysis& a);

struct SimilarityReport {
  double token_jaccard_5gram = 0.0;
  double token_jaccard_3gram = 0.0;
  double token_cosine_bow = 0.0;
  double ast_subtree_jaccard = 0.0;
  double ast_kind_cosine = 0.0;
  double cfg_struct_sim = 0.0;
  double feature_cosine = 0.0;
  double overall = 0.0;
};

SimilarityReport compare(const Analysis& a, const Analysis& b);

std::string risk_label(double score);

}  // namespace plagdet

