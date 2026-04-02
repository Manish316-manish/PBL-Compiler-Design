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

static void print_json_string(const string& s) {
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
  } catch (const exception& e) {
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

