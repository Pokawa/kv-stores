#include "internal/random_generator.h"

namespace skipvector::internal {

thread_local std::mt19937 RandomGenerator::generator_(std::random_device{}());

}
