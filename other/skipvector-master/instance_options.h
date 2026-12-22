#ifndef SKIPVECTOR_INSTANCE_OPTIONS_H
#define SKIPVECTOR_INSTANCE_OPTIONS_H

#include <cstddef>
#include <ratio>

#include "internal/random_generator.h"
#include "internal/skipvector_impl.h"
#include "versions_store_type.h"

namespace skipvector {

constexpr std::size_t kDefaultKeySize = 8;
constexpr std::size_t kDefaultValueSize = 16;
constexpr std::size_t kDefaultIndexMaxVectorSize = 32;
constexpr std::size_t kDefaultDataMaxVectorSize = 32;
constexpr std::size_t kDefaultIndexLayerCount = 32;
constexpr std::size_t kDefaultMergeThresholdRatioNumerator = 2;
constexpr std::size_t kDefaultMergeThresholdRatioDenominator = 3;
constexpr std::size_t kDefaultWholeNodeGarbageCollectionRatioNumerator = 1;
constexpr std::size_t kDefaultWholeNodeGarbageCollectionRatioDenominator = 100;

template <std::size_t key_size_ = kDefaultKeySize,
    std::size_t value_size_ = kDefaultValueSize,
    std::size_t index_max_vector_size_ = kDefaultIndexMaxVectorSize,
    std::size_t data_max_vector_size_ = kDefaultDataMaxVectorSize,
    std::size_t index_layer_count_ = kDefaultIndexLayerCount,
    class merge_threshold_ratio_ =
        std::ratio<kDefaultMergeThresholdRatioNumerator,
            kDefaultMergeThresholdRatioDenominator>,
    class whole_node_garbage_collection_ratio_ =
        std::ratio<kDefaultWholeNodeGarbageCollectionRatioNumerator,
            kDefaultWholeNodeGarbageCollectionRatioDenominator>>
class OptionsConstants {
 public:
  /**
   * MEMBERS
   */
  static constexpr std::size_t key_size = key_size_;
  static constexpr std::size_t value_size = value_size_;
  static constexpr std::size_t index_max_vector_size = index_max_vector_size_;
  static constexpr std::size_t data_max_vector_size = data_max_vector_size_;
  static constexpr std::size_t index_layer_count = index_layer_count_;
  static constexpr std::size_t index_merge_threshold =
      merge_threshold_ratio_::num * index_max_vector_size_ /
      merge_threshold_ratio_::den;
  static constexpr std::size_t data_merge_threshold =
      merge_threshold_ratio_::num * data_max_vector_size_ /
      merge_threshold_ratio_::den;
  static constexpr float whole_node_garbage_collection_probability =
      (float)whole_node_garbage_collection_ratio_::num /
      whole_node_garbage_collection_ratio_::den;

  /**
   * BUILDER METHODS
   */
  template <std::size_t new_key_size>
  using WithKeySize = OptionsConstants<new_key_size, value_size_,
      index_max_vector_size_, data_max_vector_size_, index_layer_count_,
      merge_threshold_ratio_, whole_node_garbage_collection_ratio_>;

  template <std::size_t new_value_size>
  using WithValueSize = OptionsConstants<key_size_, new_value_size,
      index_max_vector_size_, data_max_vector_size_, index_layer_count_,
      merge_threshold_ratio_, whole_node_garbage_collection_ratio_>;

  template <std::size_t new_max_index_vector_size>
  using WithIndexMaxVectorSize = OptionsConstants<key_size_, value_size_,
      new_max_index_vector_size, data_max_vector_size_, index_layer_count_,
      merge_threshold_ratio_, whole_node_garbage_collection_ratio_>;

  template <std::size_t new_max_data_vector_size>
  using WithDataMaxVectorSize = OptionsConstants<key_size_, value_size_,
      index_max_vector_size_, new_max_data_vector_size, index_layer_count_,
      merge_threshold_ratio_, whole_node_garbage_collection_ratio_>;

  template <std::size_t new_index_layer_count>
  using WithIndexLayerCount = OptionsConstants<key_size_, value_size_,
      index_max_vector_size_, data_max_vector_size_, new_index_layer_count,
      merge_threshold_ratio_, whole_node_garbage_collection_ratio_>;

  template <std::intmax_t numerator, std::intmax_t denominator>
  using WithMergeThresholdRatio = OptionsConstants<key_size_, value_size_,
      index_max_vector_size_, data_max_vector_size_, index_layer_count_,
      std::ratio<numerator, denominator>, whole_node_garbage_collection_ratio_>;

  template <std::intmax_t numerator, std::intmax_t denominator>
  using WithWholeNodeGarbageCollectionProbability =
      OptionsConstants<key_size_, value_size_, index_max_vector_size_,
          data_max_vector_size_, index_layer_count_, merge_threshold_ratio_,
          std::ratio<numerator, denominator>>;
};

using NullOptionsConstants =
    OptionsConstants<0, 0, 0, 0, 0, std::ratio<0, 1>, std::ratio<0, 1>>;

template <class constants_ = OptionsConstants<>,
    class random_generator_ = internal::RandomGenerator,
    template <class> class versions_store_ = VersionsList>
struct InstanceOptions {
  /**
   * MEMBERS
   */
  using Constants = constants_;
  using RandomGenerator = random_generator_;
  using VersionsStore = versions_store_<constants_>;

  /**
   * BUILDER FUNCTIONS
   */
  template <std::size_t new_key_size>
  using WithKeySize =
      InstanceOptions<typename constants_::template WithKeySize<new_key_size>,
          random_generator_, versions_store_>;

  template <std::size_t new_value_size>
  using WithValueSize = InstanceOptions<
      typename constants_::template WithValueSize<new_value_size>,
      random_generator_, versions_store_>;

  template <std::size_t new_max_index_vector_size>
  using WithIndexMaxVectorSize =
      InstanceOptions<typename constants_::template WithIndexMaxVectorSize<
                          new_max_index_vector_size>,
          random_generator_, versions_store_>;

  template <std::size_t new_max_data_vector_size>
  using WithDataMaxVectorSize =
      InstanceOptions<typename constants_::template WithDataMaxVectorSize<
                          new_max_data_vector_size>,
          random_generator_, versions_store_>;

  template <std::size_t new_index_layer_count>
  using WithIndexLayerCount = InstanceOptions<
      typename constants_::template WithIndexLayerCount<new_index_layer_count>,
      random_generator_, versions_store_>;

  template <std::intmax_t numerator, std::intmax_t denominator>
  using WithMergeThresholdRatio =
      InstanceOptions<typename constants_::template WithMergeThresholdRatio<
                          numerator, denominator>,
          random_generator_, versions_store_>;

  template <std::intmax_t numerator, std::intmax_t denominator>
  using WithWholeNodeGarbageCollectionProbability = InstanceOptions<
      typename constants_::template WithWholeNodeGarbageCollectionProbability<
          numerator, denominator>,
      random_generator_, versions_store_>;

  template <class new_random_generator>
  using WithRandomGenerator =
      InstanceOptions<constants_, new_random_generator, versions_store_>;

  template <template <class> class new_versions_store>
  using WithVersionsStore =
      InstanceOptions<constants_, random_generator_, new_versions_store>;

  static SkipVector* Build() {
    return new internal::SkipVectorImpl<
        InstanceOptions<constants_, random_generator_, versions_store_>>();
  }
};

}  // namespace skipvector

#endif  // SKIPVECTOR_INSTANCE_OPTIONS_H