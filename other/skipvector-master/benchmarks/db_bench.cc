// Copyright (c) 2011 The LevelDB Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file. See the AUTHORS file for names of contributors.

#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "instance_options.h"
#include "iterator.h"
#include "port/port.h"
#include "port/thread_annotations.h"
#include "skipvector.h"
#include "skipvector/env.h"
#include "skipvector/slice.h"
#include "util/histogram.h"
#include "util/mutexlock.h"
#include "util/random.h"
#include "util/testutil.h"
#include "util/timer.h"
#include "util/zipfian_generator.h"

// Comma-separated list of operations to run in the specified order
//   Actual benchmarks:
//      fillseq       -- write N values in sequential key order in async mode
//      fillrandom    -- write N values in random key order in async mode
//      overwrite     -- overwrite N values in random key order in async mode
//      fillsync      -- write N/100 values in random key order in sync mode
//      fill100K      -- write N/1000 100K values in random order in async mode
//      deleteseq     -- delete N keys in sequential order
//      deleterandom  -- delete N keys in random order
//      readseq       -- read N times sequentially
//      readrandom    -- read N times in random order
//      readmissing   -- read N missing keys in random order
//      readhot       -- read N times in random order from 1% section of DB
//      seekrandom    -- N random seeks
//      open          -- cost of opening a DB
static const char* FLAGS_benchmarks =
    "fillseq,"
    "fillsync,"
    "fillrandom,"
    "overwrite,"
    "readrandom,"
    "readrandom,"  // Extra run to allow previous compactions to quiesce
    "readseq,"
    "readrandom,"
    "readseq,"
    "fill100K,";

// Number of key/values to place in database
static int FLAGS_num = 100000;

// Number of read operations to do. If negative, do FLAGS_num reads.
static int FLAGS_reads = -1;

// Number of concurrent threads to run.
static int FLAGS_threads = 1;

constexpr static int FLAGS_key_size = 16;

// NonEmptyCount of each value
constexpr static int FLAGS_value_size = 100;

// Arrange to generate values that shrink to this fraction of
// their original size after compression
static double FLAGS_compression_ratio = 0.5;

// Print histogram of operation timings
static bool FLAGS_histogram = false;

static double FLAGS_reads_percent = 50;

static double FLAGS_updates_percent = 50;

static double FLAGS_iters_percent = 0;

static int FLAGS_iter_len = 10;

static int FLAGS_duration_seconds = 10;

static bool FLAGS_zipfian = false;

static bool FLAGS_random_write = false;

static double FLAGS_target_throughput = -1;

namespace skipvector {

namespace {
skipvector::Env* g_env = nullptr;

// Helper for quickly generating random data.
class RandomGenerator {
 private:
  std::string data_;
  int pos_;

 public:
  RandomGenerator() {
    // We use a limited amount of data over and over again and ensure
    // that it is larger than the compression window (32KB), and also
    // large enough to serve all typical value sizes we want to write.
    Random rnd(301);
    std::string piece;
    while (data_.size() < 1048576) {
      // Add a short fragment that is as compressible as specified
      // by FLAGS_compression_ratio.
      test::CompressibleString(&rnd, FLAGS_compression_ratio, 100, &piece);
      data_.append(piece);
    }
    pos_ = 0;
  }

  Slice Generate(std::size_t len) {
    if (pos_ + len > data_.size()) {
      pos_ = 0;
      assert(len < data_.size());
    }
    pos_ += len;
    return Slice(data_.data() + pos_ - len, len);
  }
};

#if defined(__linux)
Slice TrimSpace(Slice s) {
  std::size_t start = 0;
  while (start < s.size() && isspace(s[start])) {
    start++;
  }
  std::size_t limit = s.size();
  while (limit > start && isspace(s[limit - 1])) {
    limit--;
  }
  return Slice(s.data() + start, limit - start);
}
#endif

void AppendWithSpace(std::string* str, Slice msg) {
  if (msg.empty()) return;
  if (!str->empty()) {
    str->push_back(' ');
  }
  str->append(msg.data(), msg.size());
}

class Stats {
 private:
  double start_;
  double finish_;
  double seconds_;
  int done_;
  int next_report_;
  std::int64_t bytes_;
  double last_op_finish_;
  Histogram hist_;
  std::string message_;

  int read_ops_ = 0;
  // update_ops_ is used for latency test. One op equals to one batch or single
  // write.
  int update_ops_ = 0;
  int write_ops_ = 0;
  int delete_ops_ = 0;
  int iter_ops_ = 0;

  std::uint64_t read_latency = 0;
  std::uint64_t update_latency = 0;

 public:
  Stats() { Start(); }

  void Start() {
    next_report_ = 100;
    hist_.Clear();
    done_ = 0;
    bytes_ = 0;
    seconds_ = 0;
    message_.clear();
    start_ = finish_ = last_op_finish_ = g_env->NowMicros();
  }

  void Merge(const Stats& other) {
    hist_.Merge(other.hist_);
    done_ += other.done_;
    bytes_ += other.bytes_;
    seconds_ += other.seconds_;
    read_ops_ += other.read_ops_;
    update_ops_ += other.update_ops_;
    write_ops_ += other.write_ops_;
    delete_ops_ += other.delete_ops_;
    iter_ops_ += other.iter_ops_;
    read_latency += other.read_latency;
    update_latency += other.update_latency;
    if (other.start_ < start_) start_ = other.start_;
    if (other.finish_ > finish_) finish_ = other.finish_;

    // Just keep the messages from one thread
    if (message_.empty()) message_ = other.message_;
  }

  void Stop() {
    finish_ = g_env->NowMicros();
    seconds_ = (finish_ - start_) * 1e-6;
  }

  void AddMessage(Slice msg) { AppendWithSpace(&message_, msg); }

  void FinishedSingleOp() {
    if (FLAGS_histogram) {
      double now = g_env->NowMicros();
      double micros = now - last_op_finish_;
      hist_.Add(micros);
      if (micros > 20000) {
        std::fprintf(stderr, "long op: %.1f micros%30s\r", micros, "");
        std::fflush(stderr);
      }
      last_op_finish_ = now;
    }

    done_++;
    if (done_ >= next_report_) {
      if (next_report_ < 1000)
        next_report_ += 100;
      else if (next_report_ < 5000)
        next_report_ += 500;
      else if (next_report_ < 10000)
        next_report_ += 1000;
      else if (next_report_ < 50000)
        next_report_ += 5000;
      else if (next_report_ < 100000)
        next_report_ += 10000;
      else if (next_report_ < 500000)
        next_report_ += 50000;
      else
        next_report_ += 100000;
      std::fprintf(stderr, "... finished %d ops%30s\r", done_, "");
      std::fflush(stderr);
    }
  }

  void FinishedReadOp(std::uint64_t latency = 0) {
    read_ops_++;
    read_latency += latency;
  }

  void FinishedUpdateOp(std::uint64_t latency = 0) {
    update_ops_++;
    update_latency += latency;
  }

  void FinishedWriteOp() { write_ops_++; }

  void FinishedDeleteOp() { delete_ops_++; }

  void FinishedIterOp() { iter_ops_++; }

  void AddBytes(std::int64_t n) { bytes_ += n; }

  void Report(const Slice& name) {
    // Pretend at least one op was done in case we are running a benchmark
    // that does not call FinishedSingleOp().
    if (done_ < 1) done_ = 1;

    std::string extra;
    if (bytes_ > 0) {
      // Rate is computed on actual elapsed time, not the sum of per-thread
      // elapsed times.
      double elapsed = (finish_ - start_) * 1e-6;
      char rate[100];
      std::snprintf(
          rate, sizeof(rate), "%6.1f MB/s", (bytes_ / 1048576.0) / elapsed);
      extra = rate;
    }
    AppendWithSpace(&extra, message_);

    std::fprintf(stdout, "%-12s : %11.3f micros/op;%s%s\n",
        name.ToString().c_str(), seconds_ * 1e6 / done_,
        (extra.empty() ? "" : " "), extra.c_str());
    if (name == "concurrenttest") {
      double elapsed = (finish_ - start_) * 1e-6;
      int ops =
          read_ops_ + write_ops_ + delete_ops_ + FLAGS_iter_len * iter_ops_;
      std::fprintf(stdout,
          "time=%lf ops=%d reads=%d writes=%d deletes=%d iters=%d\n", elapsed,
          ops, read_ops_, write_ops_, delete_ops_, iter_ops_);
    } else if (name == "latency") {
      double elapsed = (finish_ - start_) * 1e-6;
      int ops = read_ops_ + write_ops_ + delete_ops_;
      std::fprintf(stdout,
          "time=%lf ops=%d reads=%d writes=%d deletes=%d updates=%d "
          "read_latency=%lf "
          "update_latency=%lf\n",
          elapsed, ops, read_ops_, write_ops_, delete_ops_, update_ops_,
          read_latency / static_cast<double>(read_ops_),
          update_latency / static_cast<double>(update_ops_));
    }
    if (FLAGS_histogram) {
      std::fprintf(
          stdout, "Microseconds per op:\n%s\n", hist_.ToString().c_str());
    }
    std::fflush(stdout);
  }
};

// State shared by all concurrent executions of the same benchmark.
struct SharedState {
  port::Mutex mu;
  port::CondVar cv GUARDED_BY(mu);
  int total GUARDED_BY(mu);

  // Each thread goes through the following states:
  //    (1) initializing
  //    (2) waiting for others to be initialized
  //    (3) running
  //    (4) done

  int num_initialized GUARDED_BY(mu);
  int num_done GUARDED_BY(mu);
  bool start GUARDED_BY(mu);

  explicit SharedState(int total)
      : cv(&mu), total(total), num_initialized(0), num_done(0), start(false) {}
};

// Per-thread state for concurrent executions of the same benchmark.
struct ThreadState {
  int tid;      // 0..n-1 when running in n threads
  Random rand;  // Has different seeds for different threads
  Stats stats;
  SharedState* shared;
  ScrambledZipfianGenerator* zipfian;

  explicit ThreadState(int index)
      : tid(index), rand(1000 + index), shared(nullptr), zipfian(nullptr) {}
};

}  // namespace

class Benchmark {
 private:
  SkipVector* db_;
  int num_;
  int value_size_;
  int key_size_;
  int entries_per_batch_;
  int reads_;

  void PrintHeader() {
    const int kKeySize = 16;
    PrintEnvironment();
    std::fprintf(stdout, "Keys:        %d bytes each\n", kKeySize);
    std::fprintf(stdout, "Values:      %d bytes each\n", FLAGS_value_size);
    std::fprintf(stdout, "Entries:     %d\n", num_);
    std::fprintf(stdout, "RawSize:     %.1f MB (estimated)\n",
        ((static_cast<std::int64_t>(kKeySize + FLAGS_value_size) * num_) /
            1048576.0));
    PrintWarnings();
    std::fprintf(stdout, "------------------------------------------------\n");
  }

  void PrintWarnings() {
#if defined(__GNUC__) && !defined(__OPTIMIZE__)
    std::fprintf(stdout,
        "WARNING: Optimization is disabled: benchmarks unnecessarily slow\n");
#endif
#ifndef NDEBUG
    std::fprintf(stdout,
        "WARNING: Assertions are enabled; benchmarks unnecessarily slow\n");
#endif
  }

  void PrintEnvironment() {
    std::fprintf(stdout, "SkipVector\n");

#if defined(__linux)
    time_t now = time(nullptr);
    std::fprintf(stdout, "Date:        %s",
        ctime(&now));  // ctime() adds newline

    FILE* cpuinfo = std::fopen("/proc/cpuinfo", "r");
    if (cpuinfo != nullptr) {
      char line[1000];
      int num_cpus = 0;
      std::string cpu_type;
      std::string cache_size;
      while (fgets(line, sizeof(line), cpuinfo) != nullptr) {
        const char* sep = strchr(line, ':');
        if (sep == nullptr) {
          continue;
        }
        Slice key = TrimSpace(Slice(line, sep - 1 - line));
        Slice val = TrimSpace(Slice(sep + 1));
        if (key == "model name") {
          ++num_cpus;
          cpu_type = val.ToString();
        } else if (key == "cache size") {
          cache_size = val.ToString();
        }
      }
      std::fclose(cpuinfo);
      std::fprintf(
          stdout, "CPU:         %d * %s\n", num_cpus, cpu_type.c_str());
      std::fprintf(stdout, "CPUCache:    %s\n", cache_size.c_str());
    }
#endif
  }

 public:
  Benchmark()
      : db_(nullptr),
        num_(FLAGS_num),
        value_size_(FLAGS_value_size),
        key_size_(FLAGS_key_size),
        reads_(FLAGS_reads < 0 ? FLAGS_num : FLAGS_reads) {}

  ~Benchmark() { delete db_; }

  Slice AllocateKey(std::unique_ptr<const char[]>& key_guard) {
    const char* tmp = new char[key_size_];
    key_guard.reset(tmp);
    return Slice(key_guard.get(), key_size_);
  }

  void GenerateKeyFromInt(std::uint64_t v, Slice* key, bool missing = false) {
    char* start = const_cast<char*>(key->data());
    auto number = std::to_string(v);
    if (missing) {
      std::int64_t v1 = -v;
      number = std::to_string(v1);
    }
    number = number.substr(0, key_size_);
    auto key_string = std::string(key->size() - number.size(), '0') + number;
    std::copy(std::begin(key_string), std::end(key_string), start);
  }

  std::uint32_t RandomKey(ThreadState* thread) {
    return FLAGS_zipfian ? thread->zipfian->Next()
                         : thread->rand.Uniform(FLAGS_num);
  }

  void Run() {
    PrintHeader();
    Open();

    const char* benchmarks = FLAGS_benchmarks;
    while (benchmarks != nullptr) {
      const char* sep = strchr(benchmarks, ',');
      Slice name;
      if (sep == nullptr) {
        name = benchmarks;
        benchmarks = nullptr;
      } else {
        name = Slice(benchmarks, sep - benchmarks);
        benchmarks = sep + 1;
      }

      // Reset parameters that may be overridden below
      num_ = FLAGS_num;
      reads_ = (FLAGS_reads < 0 ? FLAGS_num : FLAGS_reads);
      value_size_ = FLAGS_value_size;

      void (Benchmark::*method)(ThreadState*) = nullptr;
      bool fresh_db = false;
      int num_threads = FLAGS_threads;

      if (name == Slice("open")) {
        method = &Benchmark::OpenBench;
        num_ /= 10000;
        if (num_ < 1) num_ = 1;
      } else if (name == Slice("fillseq")) {
        fresh_db = true;
        method = &Benchmark::WriteSeq;
      } else if (name == Slice("fillseqeven")) {
        fresh_db = true;
        method = &Benchmark::WriteSeqEven;
      } else if (name == Slice("fillrandom")) {
        fresh_db = true;
        method = &Benchmark::WriteRandom;
      } else if (name == Slice("overwrite")) {
        fresh_db = false;
        method = &Benchmark::WriteRandom;
      } else if (name == Slice("fillsync")) {
        fresh_db = true;
        num_ /= 1000;
        method = &Benchmark::WriteRandom;
      } else if (name == Slice("fill100K")) {
        fresh_db = true;
        num_ /= 1000;
        value_size_ = 100 * 1000;
        method = &Benchmark::WriteRandom;
      } else if (name == Slice("readseq")) {
        method = &Benchmark::ReadSequential;
      } else if (name == Slice("readrandom")) {
        method = &Benchmark::ReadRandom;
      } else if (name == Slice("readmissing")) {
        method = &Benchmark::ReadMissing;
      } else if (name == Slice("seekrandom")) {
        method = &Benchmark::SeekRandom;
      } else if (name == Slice("readhot")) {
        method = &Benchmark::ReadHot;
      } else if (name == Slice("readrandomsmall")) {
        reads_ /= 1000;
        method = &Benchmark::ReadRandom;
      } else if (name == Slice("deleteseq")) {
        method = &Benchmark::DeleteSeq;
      } else if (name == Slice("deleterandom")) {
        method = &Benchmark::DeleteRandom;
      } else if (name == Slice("readwhilewriting")) {
        num_threads++;  // Add extra thread for writing
        method = &Benchmark::ReadWhileWriting;
      } else if (name == Slice("concurrenttest")) {
        method = &Benchmark::ConcurrentTest;
      } else if (name == Slice("latency")) {
        method = &Benchmark::Latency;
      } else {
        if (!name.empty()) {  // No error message for empty name
          std::fprintf(
              stderr, "unknown benchmark '%s'\n", name.ToString().c_str());
        }
      }

      if (fresh_db) {
        delete db_;
        db_ = nullptr;
        Open();
      }

      if (method != nullptr) {
        RunBenchmark(num_threads, name, method);
      }
    }
  }

 private:
  struct ThreadArg {
    Benchmark* bm;
    SharedState* shared;
    ThreadState* thread;
    void (Benchmark::*method)(ThreadState*);
  };

  static void ThreadBody(void* v) {
    auto* arg = reinterpret_cast<ThreadArg*>(v);
    SharedState* shared = arg->shared;
    ThreadState* thread = arg->thread;
    ScrambledZipfianGenerator zipfian(1000 + thread->tid, FLAGS_num);
    thread->zipfian = &zipfian;
    {
      MutexLock l(&shared->mu);
      shared->num_initialized++;
      if (shared->num_initialized >= shared->total) {
        shared->cv.SignalAll();
      }
      while (!shared->start) {
        shared->cv.Wait();
      }
    }

    thread->stats.Start();
    (arg->bm->*(arg->method))(thread);
    thread->stats.Stop();

    {
      MutexLock l(&shared->mu);
      shared->num_done++;
      if (shared->num_done >= shared->total) {
        shared->cv.SignalAll();
      }
    }
  }

  void RunBenchmark(
      int n, Slice name, void (Benchmark::*method)(ThreadState*)) {
    SharedState shared(n);

    auto* arg = new ThreadArg[n];
    for (int i = 0; i < n; i++) {
      arg[i].bm = this;
      arg[i].method = method;
      arg[i].shared = &shared;
      arg[i].thread = new ThreadState(i);
      arg[i].thread->shared = &shared;
      g_env->StartThread(ThreadBody, &arg[i]);
    }

    shared.mu.Lock();
    while (shared.num_initialized < n) {
      shared.cv.Wait();
    }

    shared.start = true;
    shared.cv.SignalAll();
    while (shared.num_done < n) {
      shared.cv.Wait();
    }
    shared.mu.Unlock();

    for (int i = 1; i < n; i++) {
      arg[0].thread->stats.Merge(arg[i].thread->stats);
    }
    arg[0].thread->stats.Report(name);

    for (int i = 0; i < n; i++) {
      delete arg[i].thread;
    }
    delete[] arg;
  }

  void Open() {
    assert(db_ == nullptr);
    db_ = InstanceOptions<>::WithKeySize<FLAGS_key_size>::WithValueSize<
        FLAGS_value_size>::Build();
  }

  void OpenBench(ThreadState* thread) {
    for (int i = 0; i < num_; i++) {
      delete db_;
      Open();
      thread->stats.FinishedSingleOp();
    }
  }

  void WriteSeq(ThreadState* thread) { DoWrite(thread, true); }

  void WriteSeqEven(ThreadState* thread) { DoWrite(thread, true, 2); }

  void WriteRandom(ThreadState* thread) { DoWrite(thread, false); }

  void DoWrite(ThreadState* thread, bool seq, int step = 1) {
    if (num_ != FLAGS_num) {
      char msg[100];
      std::snprintf(msg, sizeof(msg), "(%d ops)", num_);
      thread->stats.AddMessage(msg);
    }

    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    RandomGenerator gen;
    std::int64_t bytes = 0;
    for (int i = 0; i < num_; i += step) {
      const int k = seq ? i : RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      bytes += key_size_ + value_size_;
      thread->stats.FinishedSingleOp();
      db_->Put(key.data(), gen.Generate(value_size_).data());
    }
    thread->stats.AddBytes(bytes);
  }

  void ReadSequential(ThreadState* thread) {
    Iterator* iter = db_->NewIterator();
    int i = 0;
    std::int64_t bytes = 0;
    for (iter->SeekToFirst(); i < reads_ && iter->Valid(); iter->Next()) {
      bytes += key_size_ + value_size_;
      thread->stats.FinishedSingleOp();
      ++i;
    }
    delete iter;
    thread->stats.AddBytes(bytes);
  }

  void ReadRandom(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    char value[FLAGS_value_size];
    int found = 0;
    for (int i = 0; i < reads_; i++) {
      const int k = RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      if (db_->Get(key.data(), value).HasValue()) {
        found++;
      }
      thread->stats.FinishedSingleOp();
    }
    char msg[100];
    std::snprintf(msg, sizeof(msg), "(%d of %d found)", found, num_);
    thread->stats.AddMessage(msg);
  }

  void ReadMissing(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    char value[FLAGS_value_size];
    for (int i = 0; i < reads_; i++) {
      const int k = RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      db_->Get(key.data(), value);
      thread->stats.FinishedSingleOp();
    }
  }

  void ReadHot(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    char value[FLAGS_value_size];
    const int range = (FLAGS_num + 99) / 100;
    for (int i = 0; i < reads_; i++) {
      const int k = thread->rand.Uniform(range);
      GenerateKeyFromInt(k, &key);
      db_->Get(key.data(), value);
      thread->stats.FinishedSingleOp();
    }
  }

  void SeekRandom(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    int found = 0;
    for (int i = 0; i < reads_; i++) {
      Iterator* iter = db_->NewIterator();
      const int k = RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      iter->Seek(key.data());
      if (iter->Valid() && Slice(iter->Key(), FLAGS_key_size) == key) found++;
      delete iter;
      thread->stats.FinishedSingleOp();
    }
    char msg[100];
    std::snprintf(msg, sizeof(msg), "(%d of %d found)", found, num_);
    thread->stats.AddMessage(msg);
  }

  void DoDelete(ThreadState* thread, bool seq) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    RandomGenerator gen;
    for (int i = 0; i < num_; ++i) {
      const int k = seq ? i : RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      thread->stats.FinishedSingleOp();
      db_->Delete(key.data());
    }
  }

  void DeleteSeq(ThreadState* thread) { DoDelete(thread, true); }

  void DeleteRandom(ThreadState* thread) { DoDelete(thread, false); }

  void ReadWhileWriting(ThreadState* thread) {
    if (thread->tid > 0) {
      ReadRandom(thread);
    } else {
      // Special thread that keeps writing until other threads are done.
      std::unique_ptr<const char[]> key_guard;
      Slice key = AllocateKey(key_guard);
      RandomGenerator gen;
      while (true) {
        {
          MutexLock l(&thread->shared->mu);
          if (thread->shared->num_done + 1 >= thread->shared->num_initialized) {
            // Other threads have finished
            break;
          }
        }

        const int k = RandomKey(thread);
        GenerateKeyFromInt(k, &key);
        db_->Put(key.data(), gen.Generate(value_size_).data());
      }

      // Do not count any of the preceding work/delay in stats.
      thread->stats.Start();
    }
  }

  void Latency(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    RandomGenerator gen;
    char value[FLAGS_value_size];
    double nanoseconds_per_op =
        (1000.0 * 1000 * 1000) / FLAGS_target_throughput;
    std::uint64_t count = 0;
    auto start = Timer::GetTime();
    int64_t end =
        Timer::GetTime() + FLAGS_duration_seconds * 1000ULL * 1000 * 1000;

    while (Timer::GetTime() < end) {
      int prob = thread->rand.Uniform(100);
      if (prob < FLAGS_reads_percent) {
        const int k = RandomKey(thread);
        GenerateKeyFromInt(k, &key);
        auto now = Timer::GetTime();
        db_->Get(key.data(), value);
        thread->stats.FinishedReadOp(Timer::GetTime() - now);
        count++;
      } else if (prob < FLAGS_reads_percent + FLAGS_updates_percent) {
        auto k = RandomKey(thread);
        GenerateKeyFromInt(k, &key);
        k = FLAGS_random_write ? RandomKey(thread) : (k + 1 % FLAGS_num);
        bool write = thread->rand.OneIn(2);
        auto now = Timer::GetTime();
        if (write) {
          db_->Put(key.data(), gen.Generate(value_size_).data());
          thread->stats.FinishedWriteOp();
        } else {
          db_->Delete(key.data());
          thread->stats.FinishedDeleteOp();
        }

        thread->stats.FinishedUpdateOp(Timer::GetTime() - now);
        ++count;
      }
      thread->stats.FinishedSingleOp();

      if (FLAGS_target_throughput != -1) {
        auto target_time =
            static_cast<std::uint64_t>(count * nanoseconds_per_op);
        while (static_cast<uint64_t>(Timer::GetTime() - start) < target_time)
          ;
      }
    }
  }

  void ConcurrentTest(ThreadState* thread) {
    int num_threads = FLAGS_threads;
    assert(num_threads % 8 == 0);
    long num_reads = std::lround(FLAGS_reads_percent * num_threads / 100);
    long num_updates = std::lround(FLAGS_updates_percent * num_threads / 100);

    if (thread->tid < num_reads) {
      ConcurrentRead(thread);
    } else if (thread->tid < num_reads + num_updates) {
      ConcurrentUpdate(thread);
    } else {
      ConcurrentIter(thread);
    }
  }

  void ConcurrentRead(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    char value[FLAGS_value_size];
    int found = 0;
    auto start = g_env->NowMicros();
    auto end = start + FLAGS_duration_seconds * 1000000;
    auto now = g_env->NowMicros();
    std::int64_t cnt = 0;
    while (now < end) {
      const int k = RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      if (db_->Get(key.data(), value).HasValue()) {
        found++;
      }
      thread->stats.FinishedSingleOp();
      thread->stats.FinishedReadOp();
      if (++cnt % 100 == 0) {
        now = g_env->NowMicros();
      }
    }
    char msg[100];
    std::snprintf(msg, sizeof(msg), "(%d found)", found);
    thread->stats.AddMessage(msg);
  }

  void ConcurrentUpdate(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    RandomGenerator gen;
    auto start = g_env->NowMicros();
    auto end = start + FLAGS_duration_seconds * 1000000;
    auto now = g_env->NowMicros();
    std::int64_t cnt = 0;
    while (now < end) {
      int k = RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      k = FLAGS_random_write ? RandomKey(thread) : (k + 1 % FLAGS_num);
      if (thread->rand.OneIn(2)) {
        db_->Put(key.data(), gen.Generate(value_size_).data());
        thread->stats.FinishedWriteOp();
      } else {
        db_->Delete(key.data());
        thread->stats.FinishedDeleteOp();
      }
      thread->stats.FinishedSingleOp();
      if (++cnt % 100 == 0) {
        now = g_env->NowMicros();
      }
    }
  }

  void ConcurrentIter(ThreadState* thread) {
    std::unique_ptr<const char[]> key_guard;
    Slice key = AllocateKey(key_guard);
    auto start = g_env->NowMicros();
    auto end = start + FLAGS_duration_seconds * 1000000;
    auto now = g_env->NowMicros();
    std::int64_t bytes = 0;
    while (now < end) {
      Iterator* iter = db_->NewIterator();
      const int k = RandomKey(thread);
      GenerateKeyFromInt(k, &key);
      int i = 0;
      for (iter->Seek(key.data()); i < FLAGS_iter_len && iter->Valid();
           iter->Next()) {
        bytes += FLAGS_key_size + FLAGS_value_size;
        thread->stats.FinishedSingleOp();
        ++i;
      }
      thread->stats.FinishedIterOp();
      delete iter;
      now = g_env->NowMicros();
    }
    thread->stats.AddBytes(bytes);
  }
};

}  // namespace skipvector

int main(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    double d;
    int n;
    char junk;
    if (skipvector::Slice(argv[i]).starts_with("--benchmarks=")) {
      FLAGS_benchmarks = argv[i] + strlen("--benchmarks=");
    } else if (sscanf(argv[i], "--compression_ratio=%lf%c", &d, &junk) == 1) {
      FLAGS_compression_ratio = d;
    } else if (sscanf(argv[i], "--histogram=%d%c", &n, &junk) == 1 &&
               (n == 0 || n == 1)) {
      FLAGS_histogram = n;
    } else if (sscanf(argv[i], "--num=%d%c", &n, &junk) == 1) {
      FLAGS_num = n;
    } else if (sscanf(argv[i], "--reads=%d%c", &n, &junk) == 1) {
      FLAGS_reads = n;
    } else if (sscanf(argv[i], "--threads=%d%c", &n, &junk) == 1) {
      FLAGS_threads = n;
    } else if (sscanf(argv[i], "--reads_percent=%lf%c", &d, &junk) == 1) {
      FLAGS_reads_percent = d;
    } else if (sscanf(argv[i], "--updates_percent=%lf%c", &d, &junk) == 1) {
      FLAGS_updates_percent = d;
    } else if (sscanf(argv[i], "--iters_percent=%lf%c", &d, &junk) == 1) {
      FLAGS_iters_percent = d;
    } else if (sscanf(argv[i], "--iter_len=%d%c", &n, &junk) == 1) {
      FLAGS_iter_len = n;
    } else if (sscanf(argv[i], "--duration_seconds=%d%c", &n, &junk) == 1) {
      FLAGS_duration_seconds = n;
    } else if (sscanf(argv[i], "--zipfian=%d%c", &n, &junk) == 1 &&
               (n == 0 || n == 1)) {
      FLAGS_zipfian = n;
    } else if (sscanf(argv[i], "--random_write=%d%c", &n, &junk) == 1 &&
               (n == 0 || n == 1)) {
      FLAGS_random_write = n;
    } else if (sscanf(argv[i], "--target_throughput=%lf%c", &d, &junk) == 1) {
      FLAGS_target_throughput = d;
    } else {
      std::fprintf(stderr, "Invalid flag '%s'\n", argv[i]);
      std::exit(1);
    }
  }

  skipvector::g_env = skipvector::Env::Default();

  skipvector::Benchmark benchmark;
  benchmark.Run();
  return 0;
}
