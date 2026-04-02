#include "plagdet/normalize.h"

#include <sstream>

using namespace std;

namespace plagdet {

NormalizationResult normalize(const vector<Token>& in) {
  NormalizationResult res;
  res.tokens.reserve(in.size());

  unordered_map<string, string> idmap;
  int next_id = 1;

  for (size_t i = 0; i < in.size(); i++) {
    Token t = in[i];
    if (t.kind == TokKind::Identifier) {
      const string name = t.text;
      auto it = idmap.find(name);
      if (it == idmap.end()) {
        ostringstream ss;
        ss << "ID" << next_id++;
        it = idmap.emplace(name, ss.str()).first;
      }
      t.text = it->second;
      res.tokens.push_back(t);
      continue;
    }
    if (t.kind == TokKind::Number) {
      t.text = "NUM";
      res.tokens.push_back(t);
      continue;
    }
    if (t.kind == TokKind::StringLit) {
      t.text = "STR";
      res.tokens.push_back(t);
      continue;
    }
    if (t.kind == TokKind::CharLit) {
      t.text = "CHR";
      res.tokens.push_back(t);
      continue;
    }

    res.tokens.push_back(t);
  }

  res.ident_map = idmap;
  return res;
}

}  // namespace plagdet
