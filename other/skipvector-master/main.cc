#include <iostream>

#include "instance_options.h"
#include "internal/skipvector_impl.h"

int main(int, char**) {
  skipvector::internal::SkipVectorImpl<skipvector::InstanceOptions<>> map;
}
