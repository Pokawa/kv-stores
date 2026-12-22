#ifndef SKIPVECTOR_SKIPVECTOR_RUNTIME_FACTORY_H
#define SKIPVECTOR_SKIPVECTOR_RUNTIME_FACTORY_H

#include <cstddef>
#include <map>
#include <string>
#include <typeinfo>

#include "instance_options.h"
#include "internal/skipvector_impl.h"
#include "skipvector.h"
#include "versions_store_type.h"

namespace skipvector {

class SkipVectorRuntimeFactory {
 private:
  struct Params {
    std::size_t key_size, value_size;
    std::string versions_store_name;

    bool operator<(const Params& other) const {
      return key_size < other.key_size ||
             (key_size == other.key_size && value_size < other.value_size) ||
             (key_size == other.key_size && value_size == other.value_size &&
                 versions_store_name < other.versions_store_name);
    }
  };

  class SkipVectorCreator {
   public:
    virtual ~SkipVectorCreator() {}

    virtual SkipVector* Create() const = 0;
  };

  template <class Options>
  class SkipVectorCreatorImpl : public SkipVectorCreator {
   public:
    SkipVector* Create() const override {
      return new internal::SkipVectorImpl<Options>();
    }
  };

 public:
  SkipVectorRuntimeFactory() {
    Register<8, 16>();
    Register<16, 100>();
    Register<16, 100, SingleVersion>();
  }

  ~SkipVectorRuntimeFactory() {
    for (auto entry : creators_) {
      delete entry.second;
    }
  }

  template <std::size_t key_size, std::size_t value_size,
      template <class> class versions_store = VersionsList>
  void Register() {
    auto name = GetVersionsStoreName<versions_store>();
    Params params{key_size, value_size, name};
    creators_[params] = new SkipVectorCreatorImpl<typename InstanceOptions<>::
            template WithKeySize<key_size>::template WithValueSize<
                value_size>::template WithVersionsStore<versions_store>>();
  }

  template <template <class> class versions_store = VersionsList>
  SkipVector* Create(std::size_t key_size, std::size_t value_size) const {
    return Create(key_size, value_size, GetVersionsStoreName<versions_store>());
  }

 private:
  SkipVector* Create(std::size_t key_size, std::size_t value_size,
      const std::string& versions_store) const {
    Params params{key_size, value_size, versions_store};
    auto creator = creators_.find(params);
    if (creator == creators_.end()) {
      return nullptr;
    }
    return creator->second->Create();
  }

  template <template <class> class versions_store>
  std::string GetVersionsStoreName() const {
    return std::string(typeid(versions_store<NullOptionsConstants>).name());
  }

  std::map<Params, SkipVectorCreator*> creators_;
};

}  // namespace skipvector

#endif  // SKIPVECTOR_SKIPVECTOR_RUNTIME_FACTORY_H
