//
//  zipfian_generator.h
//  YCSB-C
//
//  Created by Jinglei Ren on 12/7/14.
//  Copyright (c) 2014 Jinglei Ren <jinglei@ren.systems>.
//

#ifndef SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_ZIPFIAN_GENERATOR_H
#define SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_ZIPFIAN_GENERATOR_H

#include <cassert>
#include <cmath>
#include <cstdint>
#include <random>

namespace skipvector {

const std::uint64_t kFNVOffsetBasis64 = 0xCBF29CE484222325;
const std::uint64_t kFNVPrime64 = 1099511628211;

inline std::uint64_t FNVHash64(std::uint64_t val) {
  std::uint64_t hash = kFNVOffsetBasis64;

  for (int i = 0; i < 8; i++) {
    std::uint64_t octet = val & 0x00ff;
    val = val >> 8;

    hash = hash ^ octet;
    hash = hash * kFNVPrime64;
  }
  return hash;
}

class ZipfianGenerator {
 public:
  constexpr static const double kZipfianConst = 0.99;
  static const std::uint64_t kMaxNumItems =
      (std::numeric_limits<std::uint64_t>::max() >> 24);

  ZipfianGenerator(std::uint64_t seed, std::uint64_t min, std::uint64_t max,
                   double zipfian_const = kZipfianConst)
      : num_items_(max - min + 1),
        base_(min),
        theta_(zipfian_const),
        zeta_n_(0),
        n_for_zeta_(0),
        generator(seed) {
    assert(num_items_ >= 2 && num_items_ < kMaxNumItems);
    zeta_2_ = Zeta(2, theta_);
    alpha_ = 1.0 / (1.0 - theta_);
    RaiseZeta(num_items_);
    eta_ = Eta();

    Next();
  }

  ZipfianGenerator(std::uint64_t seed, std::uint64_t num_items)
      : ZipfianGenerator(seed, 0, num_items - 1, kZipfianConst) {}

  std::uint64_t Next(std::uint64_t num_items);

  std::uint64_t Next() { return Next(num_items_); }

  std::uint64_t Last();

 private:
  ///
  /// Compute the zeta constant needed for the distribution.
  /// Remember the number of items, so if it is changed, we can recompute zeta.
  ///
  void RaiseZeta(std::uint64_t num) {
    assert(num >= n_for_zeta_);
    zeta_n_ = Zeta(n_for_zeta_, num, theta_, zeta_n_);
    n_for_zeta_ = num;
  }

  double Eta() {
    return (1 - std::pow(2.0 / num_items_, 1 - theta_)) /
           (1 - zeta_2_ / zeta_n_);
  }

  ///
  /// Calculate the zeta constant needed for a distribution.
  /// Do this incrementally from the last_num of items to the cur_num.
  /// Use the zipfian constant as theta. Remember the new number of items
  /// so that, if it is changed, we can recompute zeta.
  ///
  static double Zeta(std::uint64_t last_num, std::uint64_t cur_num,
                     double theta, double last_zeta) {
    double zeta = last_zeta;
    for (std::uint64_t i = last_num + 1; i <= cur_num; ++i) {
      zeta += 1 / std::pow(i, theta);
    }
    return zeta;
  }

  static double Zeta(std::uint64_t num, double theta) {
    return Zeta(0, num, theta, 0);
  }

  std::uint64_t num_items_;
  std::uint64_t base_;  /// Min number of items to generate

  // Computed parameters for generating the distribution
  double theta_, zeta_n_, eta_, alpha_, zeta_2_;
  std::uint64_t n_for_zeta_;  /// Number of items used to compute zeta_n
  std::uint64_t last_value_;

  std::default_random_engine generator;
  std::uniform_real_distribution<double> uniform;
};

inline std::uint64_t ZipfianGenerator::Next(std::uint64_t num) {
  assert(num >= 2 && num < kMaxNumItems);

  if (num > n_for_zeta_) {  // Recompute zeta_n and eta
    RaiseZeta(num);
    eta_ = Eta();
  }

  double u = uniform(generator);
  double uz = u * zeta_n_;

  if (uz < 1.0) {
    return last_value_ = 0;
  }

  if (uz < 1.0 + std::pow(0.5, theta_)) {
    return last_value_ = 1;
  }

  return last_value_ = base_ + num * std::pow(eta_ * u - eta_ + 1, alpha_);
}

inline std::uint64_t ZipfianGenerator::Last() { return last_value_; }

class ScrambledZipfianGenerator {
 public:
  ScrambledZipfianGenerator(
      std::uint64_t seed, std::uint64_t min, std::uint64_t max,
      double zipfian_const = ZipfianGenerator::kZipfianConst)
      : base_(min),
        num_items_(max - min + 1),
        generator_(seed, min, max, zipfian_const) {}

  ScrambledZipfianGenerator(std::uint64_t seed, std::uint64_t num_items)
      : ScrambledZipfianGenerator(seed, 0, num_items - 1) {}

  std::uint64_t Next();
  std::uint64_t Last();

 private:
  const std::uint64_t base_;
  const std::uint64_t num_items_;
  ZipfianGenerator generator_;

  std::uint64_t Scramble(std::uint64_t value) const;
};

inline std::uint64_t ScrambledZipfianGenerator::Scramble(
    std::uint64_t value) const {
  return base_ + FNVHash64(value) % num_items_;
}

inline std::uint64_t ScrambledZipfianGenerator::Next() {
  return Scramble(generator_.Next());
}

inline std::uint64_t ScrambledZipfianGenerator::Last() {
  return Scramble(generator_.Last());
}

}  // namespace skipvector

#endif  // SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_ZIPFIAN_GENERATOR_H
