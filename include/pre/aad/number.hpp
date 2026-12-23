#pragma once

#include <cmath>
#include <cstddef>
#include <vector>

#include "pre/math/normal.hpp"

namespace pre::aad {

/// Record of a calculation. Each node is one elementary operation with at most two arguments:
/// it stores where they are and the partial derivative with respect to each.
class Tape {
 public:
  using Index = std::size_t;

  /// The tape of the current thread, used by every Number.
  static Tape& active();

  Index push(Index a, double da, Index b, double db) {
    nodes_.push_back({a, b, da, db});
    return nodes_.size() - 1;
  }
  Index push_leaf() {
    const Index i = nodes_.size();
    return push(i, 0.0, i, 0.0);
  }

  [[nodiscard]] std::size_t size() const noexcept { return nodes_.size(); }
  void clear() noexcept {
    nodes_.clear();
    adjoints_.clear();
  }

  /// Forgets everything recorded after position `mark`. Memory is kept for reuse.
  void rewind(std::size_t mark) { nodes_.resize(mark); }

  /// Adds `seed` to the adjoint of `output`, then walks back from it down to node `stop`.
  /// Adjoints of nodes below `stop` accumulate, so many paths can share one set-up section.
  void propagate(Index output, double seed, std::size_t stop = 0);

  /// Second stage: walks back from node `from - 1` to the start of the tape.
  void propagate_from(std::size_t from) { walk_back(from, 0); }

  [[nodiscard]] double adjoint(Index i) const { return i < adjoints_.size() ? adjoints_[i] : 0.0; }

 private:
  struct Node {
    Index a, b;
    double da, db;
  };
  void walk_back(std::size_t end, std::size_t stop);

  std::vector<Node> nodes_;
  std::vector<double> adjoints_;
};

/// Drop-in replacement for double that records its operations on the active tape.
class Number {
 public:
  Number() : Number(0.0) {}
  Number(double value) : value_(value), index_(Tape::active().push_leaf()) {}  // NOLINT: implicit

  [[nodiscard]] double value() const noexcept { return value_; }
  [[nodiscard]] Tape::Index index() const noexcept { return index_; }
  [[nodiscard]] double adjoint() const { return Tape::active().adjoint(index_); }

  /// Result of an operation with one or two recorded arguments.
  static Number unary(double value, const Number& x, double dx) {
    return {value, Tape::active().push(x.index_, dx, x.index_, 0.0)};
  }
  static Number binary(double value, const Number& x, double dx, const Number& y, double dy) {
    return {value, Tape::active().push(x.index_, dx, y.index_, dy)};
  }

  Number& operator+=(const Number& y) { return *this = *this + y; }
  Number& operator+=(double y) { return *this = *this + y; }

  // Mixed operations with a double avoid recording the constant.
  friend Number operator+(const Number& x, const Number& y) {
    return binary(x.value_ + y.value_, x, 1.0, y, 1.0);
  }
  friend Number operator+(const Number& x, double y) { return unary(x.value_ + y, x, 1.0); }
  friend Number operator+(double x, const Number& y) { return y + x; }
  friend Number operator-(const Number& x, const Number& y) {
    return binary(x.value_ - y.value_, x, 1.0, y, -1.0);
  }
  friend Number operator-(const Number& x, double y) { return unary(x.value_ - y, x, 1.0); }
  friend Number operator-(double x, const Number& y) { return unary(x - y.value_, y, -1.0); }
  friend Number operator-(const Number& x) { return unary(-x.value_, x, -1.0); }
  friend Number operator*(const Number& x, const Number& y) {
    return binary(x.value_ * y.value_, x, y.value_, y, x.value_);
  }
  friend Number operator*(const Number& x, double y) { return unary(x.value_ * y, x, y); }
  friend Number operator*(double x, const Number& y) { return y * x; }
  friend Number operator/(const Number& x, const Number& y) {
    const double q = x.value_ / y.value_;
    return binary(q, x, 1.0 / y.value_, y, -q / y.value_);
  }
  friend Number operator/(const Number& x, double y) { return unary(x.value_ / y, x, 1.0 / y); }
  friend Number operator/(double x, const Number& y) {
    const double q = x / y.value_;
    return unary(q, y, -q / y.value_);
  }

  friend Number exp(const Number& x) {
    const double e = std::exp(x.value_);
    return unary(e, x, e);
  }
  friend Number log(const Number& x) { return unary(std::log(x.value_), x, 1.0 / x.value_); }
  friend Number sqrt(const Number& x) {
    const double r = std::sqrt(x.value_);
    return unary(r, x, 0.5 / r);
  }
  friend Number norm_cdf(const Number& x) {
    return unary(math::norm_cdf(x.value_), x, math::norm_pdf(x.value_));
  }
  /// max(x, 0): the derivative follows the branch taken.
  friend Number positive_part(const Number& x) {
    return x.value_ > 0.0 ? unary(x.value_, x, 1.0) : unary(0.0, x, 0.0);
  }

 private:
  Number(double value, Tape::Index index) : value_(value), index_(index) {}

  double value_;
  Tape::Index index_;
};

}  // namespace pre::aad
