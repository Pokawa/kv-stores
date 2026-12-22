#ifndef SKIPVECTOR_ITERATOR_H
#define SKIPVECTOR_ITERATOR_H

namespace skipvector {

class Iterator {
 public:
  virtual ~Iterator() {}

  virtual bool Valid() const = 0;

  virtual void SeekToFirst() = 0;
  virtual void Seek(const char* key) = 0;

  virtual void Next() = 0;

  virtual const char* Key() const = 0;
  virtual const char* Value() const = 0;
};

}  // namespace skipvector

#endif  // SKIPVECTOR_ITERATOR_H
