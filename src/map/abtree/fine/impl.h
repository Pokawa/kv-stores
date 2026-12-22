#pragma once

#include <atomic>
#include <cassert>
#include <iomanip>
#include <iostream>
#include <fstream>
#include <unordered_set>
#include <utility>
#include <tuple>

#include "memory/epochgc/garbage_collector.hpp"

#define RECLAIM_NODE(node) node_collector.retire((nodeptr) node)
#define DEALLOCATE_NODE(node) delete (nodeptr) node

#define arraycopy(src, srcStart, dest, destStart, len)         \
    for (int ___i = 0; ___i < (len); ++___i) {                 \
        (dest)[(destStart) + ___i] = (src)[(srcStart) + ___i]; \
    }

namespace map::abtree::fine {

    template<typename K>
    struct kvpair {
        K key;
        void *val;

        kvpair() {}
    };

    template<typename K, class Compare>
    int kv_compare(const void *_a, const void *_b) {
        const kvpair<K> *a = (const kvpair<K> *) _a;
        const kvpair<K> *b = (const kvpair<K> *) _b;
        static Compare cmp;
        return cmp(a->key, b->key) ? -1 : (cmp(b->key, a->key) ? 1 : 0);
    }

    template<typename K, typename V, int DEGREE>
    class Node {
    public:
        bool leaf;
        volatile bool marked;
        int size;
        K keys[DEGREE];
        Node<K, V, DEGREE> *ptrs[DEGREE]; // also doubles as a spot for VALUES

        atomic<int> writeVersion;
        atomic<bool> opLocked;

        bool weight;
        K searchKey; // key that can be used to find this node (even if its empty)

        class Lock {
            Node<K, V, DEGREE> *node;
            bool owned = false;
            // int versionAfterLock = -12345;
        public:
            // For the fixUnderfullNode sibling deadlock case we need to create before init
            Lock() {}

            Lock(Node<K, V, DEGREE> *_node) : node{_node} {}

            void acquire() {
                // auto start = chrono::high_resolution_clock::now();

                while (true) {
                    if (node->opLocked.load(memory_order_relaxed)) {
                        continue;
                    }

                    bool expected = false;
                    if (node->opLocked.compare_exchange_weak(expected, true)) {
                        break;
                    }
                }
                owned = true;

                // auto end = chrono::high_resolution_clock::now();
                // auto nanos = chrono::duration_cast<chrono::nanoseconds>(end - start).count();
                // GSTATS_APPEND(time_to_acquire, nanos + 1);
            }

            void release() {
                assert(owned);
                owned = false;
                // assert(versionAfterLock == node->lock.load(memory_order_acquire));
                node->opLocked.store(false, memory_order_release);
            }

            ~Lock() {
                if (owned) {
                    release();
                }
            }
        };
    };

#define nodeptr Node<K,V,DEGREE>*
#define NodeLock typename Node<K,V,DEGREE>::Lock


    enum RetCode : int {
        RETRY = 0,
        UNNECCESSARY = 0,
        FAILURE = -1,
        SUCCESS = 1,
    };

    template<typename K, typename V, int DEGREE, class Compare>
    class ABTreeOptik {
    public:
        V const NO_VALUE;
        const K NO_KEY;

    private:
        struct SearchInfo {
            nodeptr oNode;
            nodeptr oParent;
            nodeptr oGParent;
            int parentIndex = 0; // parent index in grandparent
            int nodeIndex = 0;   // node index in parent
            int keyIndex = 0;    // key index in node
            V val;
            int nodeVersion;
        };

        const int a;
        const int b;
        nodeptr entry;
        memory::epochgc::garbage_collector<Node<K, V, DEGREE>> node_collector;
        Compare compare;

    public:
        ABTreeOptik(const K anyKey, const K noKey, const V no_value);

        ~ABTreeOptik();

        bool contains(const K &key);

        V tryInsert(const K &key, const V &value);

        V tryErase(const K &key);

        V find(const K &key);

        void printDebuggingDetails();

        nodeptr getRoot();

        bool validate();

    private:
        int getKeyCount(nodeptr node);

        int getChildIndex(nodeptr node, const K &key);

        tuple<RetCode, int, V, int> tryGetKeyIndexValueVersion(nodeptr node, const K &key);

        tuple<RetCode, int, V, int> getKeyIndexValueVersion(nodeptr node, const K &key);

        nodeptr createInternalNode(bool weight, int size, K searchKey);

        nodeptr createExternalNode(bool weight, int size, K searchKey);

        void freeSubtree(nodeptr node);

        long
        validateSubtree(nodeptr node, std::unordered_set<K> &keys, ofstream &graph, ofstream &log, bool &errorFound);

        int erase(SearchInfo &info, const K &key);

        int insert(SearchInfo &info, const K &key, const V &value);

        V searchBasic(const K &key);

        int search(SearchInfo &info, const K &key, nodeptr target = NULL);

        void cleanup(const K &key);

        void fixUnderfullViolation(SearchInfo &info);

        void fixTagViolation(SearchInfo &info);
    };

    template<typename K, typename V, int DEGREE, class Compare>
    inline int ABTreeOptik<K, V, DEGREE, Compare>::getKeyCount(nodeptr node) {
        return node->leaf ? node->size : node->size - 1;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    inline int ABTreeOptik<K, V, DEGREE, Compare>::getChildIndex(nodeptr node, const K &key) {
        int nkeys = getKeyCount(node);
        int retval = 0;
        while (retval < nkeys && !compare(key, (const K &) node->keys[retval])) {
            ++retval;
        }
        return retval;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    inline tuple<RetCode, int, V, int>
    ABTreeOptik<K, V, DEGREE, Compare>::tryGetKeyIndexValueVersion(nodeptr node, const K &key) {
        uint32_t writeVersion = node->writeVersion.load(memory_order_acquire);
        if (writeVersion & 1) {
            return make_tuple(RetCode::RETRY, 0, NO_VALUE, 0);
        }

        int keyIndex = 0;
        while (keyIndex < DEGREE && node->keys[keyIndex] != key) {
            ++keyIndex;
        }
        V val = keyIndex < DEGREE ? (V) node->ptrs[keyIndex] : NO_VALUE;
        if (node->writeVersion.load(memory_order_acquire) != writeVersion) {
            return make_tuple(RetCode::RETRY, 0, NO_VALUE, 0);
        }

        // Returns the key's index, the associated value, and the version at which the
        // read occured
        return make_tuple(val == NO_VALUE ? RetCode::FAILURE : RetCode::SUCCESS, keyIndex, val, writeVersion);
    }

// Search a node for a key repeatedly until we successfully we read a consistent version
    template<typename K, typename V, int DEGREE, class Compare>
    inline tuple<RetCode, int, V, int>
    ABTreeOptik<K, V, DEGREE, Compare>::getKeyIndexValueVersion(nodeptr node, const K &key) {
        int keyIndex;
        V val;
        int writeVersion;
        do {
            while ((writeVersion = node->writeVersion.load(memory_order_acquire)) & 1) {}
            keyIndex = 0;
            while (keyIndex < DEGREE && node->keys[keyIndex] != key) {
                ++keyIndex;
            }
            val = keyIndex < DEGREE ? (V) node->ptrs[keyIndex] : NO_VALUE;
        } while (node->writeVersion.load(memory_order_acquire) != writeVersion);
        // Returns the key's index, the associated value, and the version at which the
        // read occured
        return make_tuple(val == NO_VALUE ? RetCode::FAILURE : RetCode::SUCCESS, keyIndex, val, writeVersion);
    }

    template<typename K, typename V, int DEGREE, class Compare>
    nodeptr ABTreeOptik<K, V, DEGREE, Compare>::createInternalNode(bool weight, int size,
                                                                   K searchKey) {
        // Can I initialize here too? Then I can make the fields const
        nodeptr node = new Node<K, V, DEGREE>();
        node->leaf = false;
        node->weight = weight;
        node->marked = false;
        node->opLocked = false;
        node->writeVersion = 0;
        node->size = size;
        node->searchKey = searchKey;
        for (int i = 0; i < DEGREE; ++i) {
            node->keys[i] = NO_KEY;
        }
        return node;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    nodeptr ABTreeOptik<K, V, DEGREE, Compare>::createExternalNode(bool weight, int size,
                                                                   K searchKey) {
        nodeptr node = createInternalNode(weight, size, searchKey);
        node->leaf = 1;
        return node;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    ABTreeOptik<K, V, DEGREE, Compare>::ABTreeOptik(const K anyKey,
                                                    const K noKey,
                                                    const V no_value) : NO_VALUE(no_value),
                                                                        NO_KEY(noKey),
                                                                        a(max(DEGREE / 4, 2)), b(DEGREE) {
        assert(sizeof(V) == sizeof(nodeptr));
        assert(SUCCESS == RetCode::SUCCESS);
        assert(RETRY == RetCode::RETRY);

        compare = Compare();
        // initial tree: entry is a sentinel node (with one pointer and no keys)
        //               that points to an empty node (no pointers and no keys)
        nodeptr _entryLeft = createExternalNode(true, 0, anyKey);

        //sentinel node
        nodeptr _entry = createInternalNode(true, 1, anyKey);
        _entry->ptrs[0] = _entryLeft;

        entry = _entry;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    ABTreeOptik<K, V, DEGREE, Compare>::~ABTreeOptik() {
        freeSubtree(entry);
    }

    template<typename K, typename V, int DEGREE, class Compare>
    inline nodeptr ABTreeOptik<K, V, DEGREE, Compare>::getRoot() {
        return entry;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    inline bool ABTreeOptik<K, V, DEGREE, Compare>::contains(const K &key) {
        bool retval = (searchBasic(key) != NO_VALUE);
        return retval;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    V ABTreeOptik<K, V, DEGREE, Compare>::find(const K &key) {
        auto guard = memory::epochgc::reader_guard();
        V retval = searchBasic(key);
        return retval;
    }

/* searchBasic(const K &key)
 * Basic search, returns respective value associated with key, or NO_VALUE if nothing is found
 * does not return any path information like other searches (and is therefore slightly faster)
 * called by contains() and find()
 */
    template<typename K, typename V, int DEGREE, class Compare>
    V ABTreeOptik<K, V, DEGREE, Compare>::searchBasic(const K &key) {
        nodeptr node = entry->ptrs[0];
        while (!node->leaf) node = node->ptrs[getChildIndex(node, key)];
        // Return the value
        V retval;
        tie(std::ignore, std::ignore, retval, std::ignore) = getKeyIndexValueVersion(node, key);
        return retval;
    }

/* search(SearchInfo &info, const K &key)
 * normal search used to search for a specific key, fills a SearchInfo struct so the caller
 * can manipulate the nodes around the searched for key
 */
    template<typename K, typename V, int DEGREE, class Compare>
    int ABTreeOptik<K, V, DEGREE, Compare>::search(SearchInfo &info, const K &key,
                                                   nodeptr target) {
        info.oGParent = NULL;
        info.oParent = entry;
        info.nodeIndex = 0;
        info.oNode = entry->ptrs[0];
        while (!info.oNode->leaf && (target ? info.oNode != target : true)) {
            info.oGParent = info.oParent;
            info.oParent = info.oNode;
            info.parentIndex = info.nodeIndex;
            info.nodeIndex = getChildIndex(info.oNode, key);
            info.oNode = info.oNode->ptrs[info.nodeIndex];
        }
        if (target) {
            if (info.oNode == target) return RetCode::SUCCESS;
            return RetCode::FAILURE;
        } else {
            RetCode retcode;
            tie(retcode, info.keyIndex, info.val, info.nodeVersion) = getKeyIndexValueVersion(info.oNode, key);
            return retcode;
        }
    }

    template<typename K, typename V, int DEGREE, class Compare>
    void ABTreeOptik<K, V, DEGREE, Compare>::cleanup(const K &key) {
        SearchInfo info;
        RETRY:
        info.oGParent = NULL;
        info.oParent = NULL;
        info.oNode = entry;
        do {
            info.oGParent = info.oParent;
            info.oParent = info.oNode;
            info.parentIndex = info.nodeIndex;
            info.nodeIndex = getChildIndex(info.oNode, key);
            info.oNode = info.oNode->ptrs[info.nodeIndex];

            if (!info.oNode->weight) {
                fixTagViolation(info);
                goto RETRY;
            }
            if (info.oNode->size < a && info.oParent != entry && info.oNode != entry->ptrs[0]) {
                fixUnderfullViolation(info);
                goto RETRY;
            }
        } while (!info.oNode->leaf);
    }

    template<typename K, typename V, int DEGREE, class Compare>
    V ABTreeOptik<K, V, DEGREE, Compare>::tryInsert(const K &key, const V &value) {
        auto guard = memory::epochgc::reader_guard();
        SearchInfo info;
        while (true) {
            search(info, key);
            const int insertRet = insert(info, key, value);
            if (insertRet == RetCode::SUCCESS) {
                return NO_VALUE;
            } else if (insertRet == RetCode::FAILURE) {
                return info.val;
            }
            // else retry
        }
    }

    template<typename K, typename V, int DEGREE, class Compare>
    int ABTreeOptik<K, V, DEGREE, Compare>::insert(SearchInfo &info, const K &key,
                                                   const V &value) {
        auto node = info.oNode;
        auto parent = info.oParent;

        assert(node->leaf);
        assert(!parent->leaf);

        NodeLock nodeLock(node);
        nodeLock.acquire();

        if (node->marked) {
            return RetCode::RETRY;
        }

        // Maybe do only if version changed (if branch prediction isn't bad)
        for (int i = 0; i < DEGREE; ++i) {
            if (node->keys[i] == key) {
                info.val = (V) node->ptrs[i];
                node->ptrs[i] = (nodeptr) value;
                return RetCode::FAILURE;
            }
        }
        // At this point, we are guaranteed key is not in node

        int currSize = node->size;
        if (currSize < b) {
            // we have the capacity to fit this new key
            // find empty slot
            for (int i = 0; i < DEGREE; ++i) {
                if (node->keys[i] == NO_KEY) {
                    int oldVer = node->writeVersion.load(memory_order_relaxed);
                    node->writeVersion.store(oldVer + 1, memory_order_relaxed);
                    node->keys[i] = key;
                    node->ptrs[i] = (nodeptr) value;
                    ++node->size;
                    node->writeVersion.store(oldVer + 2, memory_order_release);
                    return RetCode::SUCCESS;
                }
            }
            assert(false); // SHOULD NEVER HAPPEN
        } else {
            NodeLock parentLock(parent);
            parentLock.acquire();

            if (parent->marked) {
                return RetCode::RETRY;
            }

            // OVERFLOW
            // We do not have room for this key, we need to make new nodes so it fits
            // first, we create a std::pair of large arrays
            // containing too many keys and pointers to fit in a single node

            kvpair<K> tosort[DEGREE + 1];
            int k = 0;
            for (int i = 0; i < DEGREE; i++) {
                if (node->keys[i] != NO_KEY) {
                    tosort[k].key = node->keys[i];
                    tosort[k].val = node->ptrs[i];
                    ++k;
                }
            }
            tosort[k].key = key;
            tosort[k].val = (void *) value;
            ++k;
            qsort(tosort, k, sizeof(kvpair<K>), kv_compare<K, Compare>);

            // create new node(s):
            // since the new arrays are too big to fit in a single node,
            // we replace l by a new subtree containing three new nodes:
            // a parent, and two leaves;
            // the array contents are then split between the two new leaves

            const int leftSize = k / 2;
            auto left = createExternalNode(true, leftSize, tosort[0].key);
            for (int i = 0; i < leftSize; i++) {
                left->keys[i] = tosort[i].key;
                left->ptrs[i] = (nodeptr) tosort[i].val;
            }

            const int rightSize = (DEGREE + 1) - leftSize;
            auto right = createExternalNode(true, rightSize, tosort[leftSize].key);
            for (int i = 0; i < rightSize; i++) {
                right->keys[i] = tosort[i + leftSize].key;
                right->ptrs[i] = (nodeptr) tosort[i + leftSize].val;
            }

            // note: weight of new internal node n will be zero,
            //       unless it is the root; this is because we test
            //       p == entry, above; in doing this, we are actually
            //       performing Root-Zero at the same time as this Overflow
            //       if n will become the root
            auto replacementNode = createInternalNode(parent == entry, 2, tosort[leftSize].key);
            replacementNode->keys[0] = tosort[leftSize].key;
            replacementNode->ptrs[0] = left;
            replacementNode->ptrs[1] = right;

            // If the parent is not marked, parent->ptrs[info.nodeIndex] is guaranteed to contain
            // node since any update to parent would have deleted node (and hence we would have
            // returned at the node->marked check)
            parent->ptrs[info.nodeIndex] = replacementNode;
            node->marked = true;

            // Manully unlock so we can fix the tag
            parentLock.release();
            nodeLock.release();
            RECLAIM_NODE(node);
            cleanup(tosort[leftSize].key);
            return RetCode::SUCCESS;
        }
        assert(false);
        return RetCode::RETRY;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    V ABTreeOptik<K, V, DEGREE, Compare>::tryErase(const K &key) {
        auto guard = memory::epochgc::reader_guard();

        SearchInfo info;
        while (true) {
            const int res = search(info, key);
            if (res == RetCode::FAILURE) {
                return NO_VALUE;
            }

            const int eraseRet = erase(info, key);
            if (eraseRet == RetCode::SUCCESS) {
                return info.val;
            } else if (eraseRet == RetCode::FAILURE) {
                return NO_VALUE;
            }
            // else retry
        }
    }

    template<typename K, typename V, int DEGREE, class Compare>
    int ABTreeOptik<K, V, DEGREE, Compare>::erase(SearchInfo &info, const K &key) {
        auto node = info.oNode;
        auto parent = info.oParent;
        auto gParent = info.oGParent;
        assert(node->leaf);
        assert(!parent->leaf);
        assert(gParent == NULL || !gParent->leaf);

        NodeLock nodeLock(node);
        nodeLock.acquire();
        // if (!nodeLock.tryAcquire(tid)) {
        //     return RetCode::RETRY;
        // }

        if (node->marked) {
            return RetCode::RETRY;
        }

        // See branch prediction note in insert
        // Could use keyIndex here in best case
        int newSize = node->size - 1;
        for (int i = 0; i < DEGREE; ++i) {
            if (node->keys[i] == key) {
                int oldVer = node->writeVersion.load(memory_order_relaxed);
                node->writeVersion.store(oldVer + 1, memory_order_relaxed);
                node->keys[i] = NO_KEY;
                info.val = (V) node->ptrs[i];
                node->size = newSize;
                node->writeVersion.store(oldVer + 2, memory_order_release);
                if (newSize == a - 1) {
                    nodeLock.release();
                    cleanup(node->searchKey);
                }
                return RetCode::SUCCESS;
            }
        }

        return RetCode::FAILURE;
    }

    template<typename K, typename V, int DEGREE, class Compare>
    void ABTreeOptik<K, V, DEGREE, Compare>::fixTagViolation(SearchInfo &info) {
        auto node = info.oNode;
        auto parent = info.oParent;
        auto gParent = info.oGParent;
        assert(!node->leaf);
        assert(!parent->leaf);
        assert(gParent);
        assert(!gParent->leaf);

        NodeLock nodeLock(node);
        nodeLock.acquire();
        if (node->marked) {
            return;
        }

        NodeLock parentLock(parent);
        parentLock.acquire();
        if (parent->marked) {
            return;
        }

        NodeLock gParentLock(gParent);
        gParentLock.acquire();
        if (gParent->marked) {
            return;
        }

        const int psize = parent->size;
        const int nsize = node->size;
        // We don't ever change the size of a tag node, so its size should always be 2
        assert(nsize == 2);
        const int c = psize + nsize;
        const int size = c - 1;

        if (size <= b) {
            /**
             * Absorb
             */

            // create new node(s)
            // the new arrays are small enough to fit in a single node,
            // so we replace p by a new internal node.
            nodeptr absorber = createInternalNode(true, size, NO_KEY);
            arraycopy(parent->ptrs, 0, absorber->ptrs, 0, info.nodeIndex);
            arraycopy(node->ptrs, 0, absorber->ptrs, info.nodeIndex, nsize);
            arraycopy(parent->ptrs, info.nodeIndex + 1, absorber->ptrs, info.nodeIndex + nsize,
                      psize - (info.nodeIndex + 1));

            arraycopy(parent->keys, 0, absorber->keys, 0, info.nodeIndex);
            arraycopy(node->keys, 0, absorber->keys, info.nodeIndex, getKeyCount(node));
            arraycopy(parent->keys, info.nodeIndex, absorber->keys, info.nodeIndex + getKeyCount(node),
                      getKeyCount(parent) - info.nodeIndex);
            //hate this
            absorber->searchKey = absorber->keys[0]; // TODO: verify this is same as in llx/scx abtree
            assert(absorber->searchKey != NO_KEY);

            gParent->ptrs[info.parentIndex] = absorber;
            node->marked = true;
            parent->marked = true;
            RECLAIM_NODE(node);
            RECLAIM_NODE(parent);

            return;
        } else {
            /**
             * Split
             */

            // merge keys of p and l into one big array (and similarly for children)
            // (we essentially replace the pointer to l with the contents of l)
            K keys[2 * DEGREE];
            nodeptr ptrs[2 * DEGREE];
            arraycopy(parent->ptrs, 0, ptrs, 0, info.nodeIndex);
            arraycopy(node->ptrs, 0, ptrs, info.nodeIndex, nsize);
            arraycopy(parent->ptrs, info.nodeIndex + 1, ptrs, info.nodeIndex + nsize, psize - (info.nodeIndex + 1));
            arraycopy(parent->keys, 0, keys, 0, info.nodeIndex);
            arraycopy(node->keys, 0, keys, info.nodeIndex, getKeyCount(node));
            arraycopy(parent->keys, info.nodeIndex, keys, info.nodeIndex + getKeyCount(node),
                      getKeyCount(parent) - info.nodeIndex);

            // the new arrays are too big to fit in a single node,
            // so we replace p by a new internal node and two new children.
            //
            // we take the big merged array and split it into two arrays,
            // which are used to create two new children u and v.
            // we then create a new internal node (whose weight will be zero
            // if it is not the root), with u and v as its children.

            // create new node(s)
            const int leftSize = size / 2;
            auto left = createInternalNode(true, leftSize, keys[0]);
            arraycopy(keys, 0, left->keys, 0, leftSize - 1);
            arraycopy(ptrs, 0, left->ptrs, 0, leftSize);

            const int rightSize = size - leftSize;
            auto right = createInternalNode(true, rightSize, keys[leftSize]);
            arraycopy(keys, leftSize, right->keys, 0, rightSize - 1);
            arraycopy(ptrs, leftSize, right->ptrs, 0, rightSize);

            // note: keys[leftSize - 1] should be the same as n->keys[0]
            auto newNode = createInternalNode(gParent == entry, 2, keys[leftSize - 1]);
            newNode->keys[0] = keys[leftSize - 1];
            newNode->ptrs[0] = left;
            newNode->ptrs[1] = right;

            // note: weight of new internal node n will be zero,
            //       unless it is the root; this is because we test
            //       gp == entry, above; in doing this, we are actually
            //       performing Root-Zero at the same time as this Overflow
            //       if n will become the root

            gParent->ptrs[info.parentIndex] = newNode;
            node->marked = true;
            parent->marked = true;
            RECLAIM_NODE(node);
            RECLAIM_NODE(parent);
            return;
        }
        assert(false);
    }

    template<typename K, typename V, int DEGREE, class Compare>
    void ABTreeOptik<K, V, DEGREE, Compare>::fixUnderfullViolation(SearchInfo &info) {
        nodeptr node = info.oNode;
        nodeptr parent = info.oParent;
        nodeptr gParent = info.oGParent;
        nodeptr sibling = NULL;

        // assert: gp != NULL (because if AbsorbSibling or Distribute can be applied, then p is not the root)
        int siblingIndex = (info.nodeIndex > 0 ? info.nodeIndex - 1 : 1);
        // Don't need a lock on parent here because if the pointer to sibling changes to a different node
        // after this, sibling will be marked (Invariant: when a pointer switches away from a node, the node
        // is marked)
        sibling = parent->ptrs[siblingIndex];

        // Prevent deadlocks by acquiring left node first
        NodeLock nodeLock;
        NodeLock siblingLock;
        int leftIndex;
        int rightIndex;
        nodeptr left = NULL;
        nodeptr right = NULL;
        if (siblingIndex < info.nodeIndex) {
            left = sibling;
            right = node;
            leftIndex = siblingIndex;
            rightIndex = info.nodeIndex;
            siblingLock = NodeLock(sibling);
            siblingLock.acquire();
            nodeLock = NodeLock(node);
            nodeLock.acquire();
        } else {
            left = node;
            right = sibling;
            leftIndex = info.nodeIndex;
            rightIndex = siblingIndex;
            nodeLock = NodeLock(node);
            nodeLock.acquire();
            siblingLock = NodeLock(sibling);
            siblingLock.acquire();
        }

        // Repeat this check, this might have changed while we locked viol
        if (node->size >= a || node->marked || sibling->marked) {
            return; // no degree violation at viol
        }

        NodeLock parentLock(parent);
        parentLock.acquire();
        if (parent->marked) {
            return;
        }

        NodeLock gParentLock(gParent);
        gParentLock.acquire();
        if (gParent->marked) {
            return;
        }

        // we can only apply AbsorbSibling or Distribute if there are no
        // weight violations at parent, node, or sibling.
        // There are none at parent or node otherwise we would have fixed them already.
        if (!sibling->weight) {
            return;
        }

        // assert: there are no weight violations at parent, node or sibling
        assert(parent->weight && node->weight && sibling->weight);
        // assert: l and s are either both leaves or both internal nodes
        //         (because there are no weight violations at these nodes)
        assert((node->leaf && sibling->leaf) || (!node->leaf && !sibling->leaf));

        // also note that p->size >= a >= 2

        int lsize = left->size;
        int rsize = right->size;
        int psize = parent->size;
        int size = lsize + rsize;
        // assert(left->weight && right->weight); // or version # has changed

        if (size < 2 * a) {
            /**
             * AbsorbSibling
             */

            nodeptr newNode = NULL;
            // create new node(s))
            int keyCounter = 0, ptrCounter = 0;
            if (left->leaf) {
                //duplicate code can be cleaned up, but it would make it far less readable...
                nodeptr newNodeExt = createExternalNode(true, size, node->searchKey);
                for (int i = 0; i < DEGREE; i++) {
                    if (left->keys[i] != NO_KEY) {
                        newNodeExt->keys[keyCounter++] = left->keys[i];
                        newNodeExt->ptrs[ptrCounter++] = left->ptrs[i];
                    }
                }
                assert(right->leaf);
                for (int i = 0; i < DEGREE; i++) {
                    if (right->keys[i] != NO_KEY) {
                        newNodeExt->keys[keyCounter++] = right->keys[i];
                        newNodeExt->ptrs[ptrCounter++] = right->ptrs[i];
                    }
                }
                newNode = newNodeExt;
            } else {
                nodeptr newNodeInt = createInternalNode(true, size, node->searchKey);
                for (int i = 0; i < getKeyCount(left); i++) {
                    newNodeInt->keys[keyCounter++] = left->keys[i];
                }
                newNodeInt->keys[keyCounter++] = parent->keys[leftIndex];
                for (int i = 0; i < lsize; i++) {
                    newNodeInt->ptrs[ptrCounter++] = left->ptrs[i];
                }
                assert(!right->leaf);
                for (int i = 0; i < getKeyCount(right); i++) {
                    newNodeInt->keys[keyCounter++] = right->keys[i];
                }
                for (int i = 0; i < rsize; i++) {
                    newNodeInt->ptrs[ptrCounter++] = right->ptrs[i];
                }
                newNode = newNodeInt;
            }

            // now, we atomically replace p and its children with the new nodes.
            // if appropriate, we perform RootAbsorb at the same time.
            if (gParent == entry && psize == 2) {
                assert(info.parentIndex == 0);
                gParent->ptrs[info.parentIndex] = newNode;
                node->marked = true;
                parent->marked = true;
                sibling->marked = true;
                RECLAIM_NODE(node);
                RECLAIM_NODE(parent);
                RECLAIM_NODE(sibling);

                return;
            } else {
                assert(gParent != entry || psize > 2);
                // create n from p by:
                // 1. skipping the key for leftindex and child pointer for ixToS
                // 2. replacing l with newl
                auto newParent = createInternalNode(true, psize - 1, parent->searchKey);
                for (int i = 0; i < leftIndex; i++) {
                    newParent->keys[i] = parent->keys[i];
                }
                for (int i = 0; i < siblingIndex; i++) {
                    newParent->ptrs[i] = parent->ptrs[i];
                }
                for (int i = leftIndex + 1; i < getKeyCount(parent); i++) {
                    newParent->keys[i - 1] = parent->keys[i];
                }
                for (int i = info.nodeIndex + 1; i < psize; i++) {
                    newParent->ptrs[i - 1] = parent->ptrs[i];
                }

                // replace l with newl in n's pointers
                newParent->ptrs[info.nodeIndex - (info.nodeIndex > siblingIndex)] = newNode;

                gParent->ptrs[info.parentIndex] = newParent;
                node->marked = true;
                parent->marked = true;
                sibling->marked = true;
                RECLAIM_NODE(node);
                RECLAIM_NODE(parent);
                RECLAIM_NODE(sibling);

                return;
            }

        } else {
            /**
             * Distribute
             */

            int leftSize = size / 2;
            int rightSize = size - leftSize;

            nodeptr newLeft = NULL;
            nodeptr newRight = NULL;

            kvpair<K> tosort[2 * DEGREE];

            // combine the contents of l and s (and one key from p if l and s are internal)

            int keyCounter = 0;
            int valCounter = 0;
            if (left->leaf) {
                assert(right->leaf);
                for (int i = 0; i < DEGREE; i++) {
                    if (left->keys[i] != NO_KEY) {
                        tosort[keyCounter++].key = left->keys[i];
                        tosort[valCounter++].val = left->ptrs[i];
                    }
                }
            } else {
                for (int i = 0; i < getKeyCount(left); i++) {
                    tosort[keyCounter++].key = left->keys[i];
                }
                for (int i = 0; i < lsize; i++) {
                    tosort[valCounter++].val = left->ptrs[i];
                }
            }

            if (!left->leaf) tosort[keyCounter++].key = parent->keys[leftIndex];

            if (right->leaf) {
                assert(left->leaf);
                for (int i = 0; i < DEGREE; i++) {
                    if (right->keys[i] != NO_KEY) {
                        tosort[keyCounter++].key = right->keys[i];
                        tosort[valCounter++].val = right->ptrs[i];
                    }
                }
            } else {
                for (int i = 0; i < getKeyCount(right); i++) {
                    tosort[keyCounter++].key = right->keys[i];
                }
                for (int i = 0; i < rsize; i++) {
                    tosort[valCounter++].val = right->ptrs[i];
                }
            }

            if (left->leaf) qsort(tosort, keyCounter, sizeof(kvpair<K>), kv_compare<K, Compare>);

            keyCounter = 0;
            valCounter = 0;
            K pivot;

            if (left->leaf) {
                nodeptr newLeftExt = createExternalNode(true, leftSize, NO_KEY);
                for (int i = 0; i < leftSize; i++) {
                    newLeftExt->keys[i] = tosort[keyCounter++].key;
                    newLeftExt->ptrs[i] = (nodeptr) tosort[valCounter++].val;
                }
                newLeft = newLeftExt;
                newLeft->searchKey = newLeftExt->keys[0];
                assert(newLeft->searchKey != NO_KEY);
                pivot = tosort[keyCounter].key;

            } else {
                nodeptr newLeftInt = createInternalNode(true, leftSize, NO_KEY);
                for (int i = 0; i < leftSize - 1; i++) {
                    newLeftInt->keys[i] = tosort[keyCounter++].key;
                }
                for (int i = 0; i < leftSize; i++) {
                    newLeftInt->ptrs[i] = (nodeptr) tosort[valCounter++].val;
                }
                newLeft = newLeftInt;
                newLeft->searchKey = newLeftInt->keys[0];
                assert(newLeft->searchKey != NO_KEY);
                pivot = tosort[keyCounter++].key;
            }

            // reserve one key for the parent (to go between newleft and newright))

            if (right->leaf) {
                assert(left->leaf);
                auto newRightExt = createExternalNode(true, rightSize, NO_KEY);
                for (int i = 0; i < rightSize - !left->leaf; i++) {
                    newRightExt->keys[i] = tosort[keyCounter++].key;
                }
                newRight = newRightExt;
                newRight->searchKey = newRightExt->keys[0]; // TODO: verify searchKey setting is same as llx/scx based version
                assert(newRight->searchKey != NO_KEY);
                for (int i = 0; i < rightSize; i++) {
                    newRight->ptrs[i] = (nodeptr) tosort[valCounter++].val;
                }
            } else {
                nodeptr newRightInt = createInternalNode(true, rightSize, NO_KEY);
                for (int i = 0; i < rightSize - !left->leaf; i++) {
                    newRightInt->keys[i] = tosort[keyCounter++].key;
                }
                newRight = newRightInt;
                newRight->searchKey = newRightInt->keys[0];
                assert(newRight->searchKey != NO_KEY);
                for (int i = 0; i < rightSize; i++) {
                    newRight->ptrs[i] = (nodeptr) tosort[valCounter++].val;
                }
            }

            // in this case we replace the parent, despite not having to in the llx/scx version...
            // this is a holdover from kcas. experiments show this case almost never occurs, though, so perf impact is negligible.
            auto newParent = createInternalNode(parent->weight, psize, parent->searchKey);
            arraycopy(parent->keys, 0, newParent->keys, 0, getKeyCount(parent));
            arraycopy(parent->ptrs, 0, newParent->ptrs, 0, psize);
            newParent->ptrs[leftIndex] = newLeft;
            newParent->ptrs[rightIndex] = newRight;
            newParent->keys[leftIndex] = pivot;

            gParent->ptrs[info.parentIndex] = newParent;
            node->marked = true;
            parent->marked = true;
            sibling->marked = true;
            RECLAIM_NODE(node);
            RECLAIM_NODE(parent);
            RECLAIM_NODE(sibling);

            return;
        }
        assert(false);
    }

    template<typename K, typename V, int DEGREE, class Compare>
    void ABTreeOptik<K, V, DEGREE, Compare>::freeSubtree(nodeptr node) {
        if (!node->leaf) {
            for (int i = 0; i < node->size; i++) {
                freeSubtree(node->ptrs[i]);
            }
        }
        DEALLOCATE_NODE(node);
    }
}