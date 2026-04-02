#include "plagdet/analyzer.h"

#include <algorithm>

#include "plagdet/lexer.h"
#include "plagdet/normalize.h"
#include "plagdet/similarity.h"
#include "plagdet/util.h"

using namespace std;

namespace plagdet {

static unordered_map<string, double> feature_vector_from_parser(const Parser& p,
                                                                int astDepth,
                                                                const CfgSummary& cfg,
                                                                const unordered_map<string, int>& astKinds) {
  unordered_map<string, double> f;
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

Analysis analyze_file(const string& path) {
  Analysis a;
  a.path = path;
  string src = util::read_file(path);

  a.stripped = strip_comments(src);
  a.raw_tokens = lex(a.stripped);

  NormalizationResult norm = normalize(a.raw_tokens);
  a.norm_tokens = norm.tokens;

  a.parser = new Parser(a.norm_tokens);
  a.ast = a.parser->parse_translation_unit();

  a.astDepth = ast_depth(a.ast);
  ast_collect_kinds(a.ast, a.astKindCounts);

  a.astSubtreeHashes.clear();
  ast_subtree_hash(a.ast, a.astSubtreeHashes);
  for (size_t i = 0; i < a.astSubtreeHashes.size(); i++) a.astHashSet.insert(a.astSubtreeHashes[i]);

  a.cfg = cfg_summarize(a.ast);

  a.features = feature_vector_from_parser(*a.parser, a.astDepth, a.cfg, a.astKindCounts);

  a.kgram5 = token_kgram_hashes(a.norm_tokens, 5);
  a.kgram3 = token_kgram_hashes(a.norm_tokens, 3);

  for (size_t i = 0; i < a.norm_tokens.size(); i++) {
    const Token& t = a.norm_tokens[i];
    if (t.kind == TokKind::End) break;
    a.tokenFreq[t.text] += 1.0;
  }

  return a;
}

void free_analysis(Analysis& a) {
  delete a.ast;
  a.ast = nullptr;
  delete a.parser;
  a.parser = nullptr;
}

SimilarityReport compare(const Analysis& a, const Analysis& b) {
  SimilarityReport r;
  r.token_jaccard_5gram = jaccard_set(a.kgram5, b.kgram5);
  r.token_jaccard_3gram = jaccard_set(a.kgram3, b.kgram3);
  r.token_cosine_bow = cosine_counts(a.tokenFreq, b.tokenFreq);

  r.ast_subtree_jaccard = jaccard_set(a.astHashSet, b.astHashSet);

  unordered_map<string, double> ak, bk;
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

string risk_label(double score) {
  if (score >= 0.85) return "very_high";
  if (score >= 0.70) return "high";
  if (score >= 0.50) return "medium";
  if (score >= 0.30) return "low";
  return "very_low";
}

}  // namespace plagdet
