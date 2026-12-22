#ifndef SKIPVECTOR_INTERNAL_HEIGHT_GENERATOR_H
#define SKIPVECTOR_INTERNAL_HEIGHT_GENERATOR_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>

namespace skipvector::internal {

class RandomGenerator {
 public:
  RandomGenerator(std::size_t max_height, float p_param)
      : real_distribution_(0.0, 1.0),
        max_height_(max_height),
        geometric_distribution_quantile_x_(new float[max_height + 1]) {
    GenerateQuantileTable(p_param);
  }

  virtual ~RandomGenerator() { delete[] geometric_distribution_quantile_x_; }

  virtual std::size_t GenerateHeight() {
    auto x = GenerateFloat();
    float* y =
        std::lower_bound(geometric_distribution_quantile_x_,
                         geometric_distribution_quantile_x_ + max_height_, x);
    return y - geometric_distribution_quantile_x_;
  }

  virtual float GenerateFloat() { return real_distribution_(generator_); }

 private:
  void GenerateQuantileTable(float p) {
    for (std::size_t i = 0; i < max_height_ + 1; ++i) {
      geometric_distribution_quantile_x_[i] = CumulativeDistribution(i, p);
    }
  }

  float CumulativeDistribution(std::size_t x, float p) {
    return 1 - std::pow(1 - p, x + 1);
  }

  static thread_local std::mt19937 generator_;

  std::uniform_real_distribution<float> real_distribution_;
  std::size_t max_height_;
  float* geometric_distribution_quantile_x_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_HEIGHT_GENERATOR_H
