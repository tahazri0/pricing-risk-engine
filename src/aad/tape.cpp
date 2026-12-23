#include "pre/aad/number.hpp"

namespace pre::aad {

Tape& Tape::active() {
  thread_local Tape tape;
  return tape;
}

void Tape::propagate(Index output, double seed, std::size_t stop) {
  if (adjoints_.size() < nodes_.size()) adjoints_.resize(nodes_.size(), 0.0);
  adjoints_[output] += seed;
  walk_back(output + 1, stop);
}

void Tape::walk_back(std::size_t end, std::size_t stop) {
  for (std::size_t i = end; i-- > stop;) {
    const double adj = adjoints_[i];
    if (adj == 0.0) continue;
    const Node& n = nodes_[i];
    if (n.a == i) continue;  // leaf: keeps its adjoint, which is the derivative we want
    adjoints_[n.a] += adj * n.da;
    adjoints_[n.b] += adj * n.db;
    // Path nodes are recycled after a rewind, so their adjoints must go back to zero.
    if (i >= stop && stop > 0) adjoints_[i] = 0.0;
  }
}

}  // namespace pre::aad
