#ifndef ORDERED_MAP_MAP_H
#define ORDERED_MAP_MAP_H

// interface
#include "imap.h"

// red black tree
#include "rbtree/none/tree.h"
#include "rbtree/coarse/tree.h"
#include "rbtree/fine/tree.h"
#include "rbtree/free/tree.h"

// skiplist
#include "skiplist/none/skiplist.h"
#include "skiplist/coarse/skiplist.h"
#include "skiplist/fine/skiplist.h"
#include "skiplist/free/skiplist.h"

// skipvector
#include "skipvector/none/skipvector.h"
#include "skipvector/coarse/skipvector.h"
#include "skipvector/fine/skipvector.h"

// abtree
#include "abtree/none/tree.h"
#include "abtree/coarse/tree.h"
#include "abtree/fine/tree.h"
#include "abtree/free/tree.h"

// red black tree aliases
template<class K, class V>
using none_rbtree = map::rbtree::none::tree<K, V>;

template<class K, class V>
using coarse_rbtree = map::rbtree::coarse::tree<K, V>;

template<class K, class V>
using fine_rbtree = map::rbtree::fine::tree<K, V>;

template<class K, class V>
using free_rbtree = map::rbtree::free::tree<K, V>;


// skiplist aliases
template<class K, class V>
using none_skiplist = map::skiplist::none::skiplist<K, V>;

template<class K, class V>
using coarse_skiplist = map::skiplist::coarse::skiplist<K, V>;

template<class K, class V>
using fine_skiplist = map::skiplist::fine::skiplist<K, V>;

template<class K, class V>
using free_skiplist = map::skiplist::free::skiplist<K, V>;


// skipvector aliases
template<class K, class V, std::size_t max_layers = 32, std::size_t node_size = 32>
using none_skipvector = map::skipvector::none::skipvector<K, V, max_layers, node_size>;

template<class K, class V, std::size_t max_layers = 32, std::size_t node_size = 32>
using coarse_skipvector = map::skipvector::coarse::skipvector<K, V, max_layers, node_size>;

template<class K, class V, std::size_t max_layers = 32, std::size_t node_size = 32>
using fine_skipvector = map::skipvector::fine::skipvector<K, V, max_layers, node_size>;


// abtree aliases
template<class K, class V, std::size_t node_size = 32>
using none_abtree = map::abtree::none::tree<K, V, node_size>;

template<class K, class V, std::size_t node_size = 32>
using coarse_abtree = map::abtree::coarse::tree<K, V, node_size>;

template<class K, class V, std::size_t node_size = 32>
using fine_abtree = map::abtree::fine::tree<K, V, node_size>;

template<class K, class V, std::size_t node_size = 32>
using free_abtree = map::abtree::free::tree<K, V, node_size>;





#endif //ORDERED_MAP_MAP_H
