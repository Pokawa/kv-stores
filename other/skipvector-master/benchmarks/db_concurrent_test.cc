#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "instance_options.h"
#include "iterator.h"
#include "skipvector.h"
#include "status.h"
#include "util/testutil.h"

/**
 * keys and values are zero terminated
 */
constexpr std::size_t kKeySize = 100;
constexpr std::size_t kValueSize = 100;

void WriteZeroTerminated(
    char* buffer, const std::string& value, std::size_t length) {
  std::memset(buffer, 0, length);
  std::memcpy(buffer, value.c_str(), value.size());
}

void GenerateKeyFromInt(char* key, int random_value) {
  std::string key_string = std::to_string(random_value);
  WriteZeroTerminated(key, key_string, kKeySize);
}

namespace skipvector {

struct ScenarioConfiguration {
  float get_frac = 0.33f;
  float put_del_frac = 0.33f;
  float snap_frac = 0.33f;

  int ops_per_snap = 10;
  float gets_per_snap_frac = 0.5f;  // the other fraction are scans
  int snap_iter_size = 13;          // whole iteration counted as an snapshot op

  int keys = 10;

  int operations_per_timestamp = 5;
};

enum class EventType { kTimestamp, kGet, kPut, kDelete, kSnapshot };

struct Event {
  EventType type;
  int thread_id = 0;
  int seq = 0;

  explicit Event(EventType type) : type(type) {}

  virtual std::string ToString() const {
    std::ostringstream oss;
    oss << TypeToString(type) << " " << thread_id << " " << seq << " ";
    return oss.str();
  }

  static std::string OptionalToString(const std::optional<std::string>& s) {
    return s ? *s : "nullptr";
  }

  static std::string TypeToString(EventType t) {
    switch (t) {
      case EventType::kTimestamp:
        return "Ts";
      case EventType::kGet:
        return "Get";
      case EventType::kPut:
        return "Put";
      case EventType::kDelete:
        return "Del";
      case EventType::kSnapshot:
        return "Snp";
    }
    return "Unknown Type";
  }
};

struct TimestampEvent : public Event {
  std::uint64_t timestamp;

  explicit TimestampEvent(std::uint64_t timestamp)
      : Event(EventType::kTimestamp), timestamp(timestamp) {}

  std::string ToString() const override {
    std::ostringstream oss;
    oss << Event::ToString() << timestamp << " ";
    return oss.str();
  }
};

struct GetEvent : public Event {
  int key;
  std::optional<std::string> value;

  GetEvent(int key, std::optional<std::string> value)
      : Event(EventType::kGet), key(key), value(std::move(value)) {}

  std::string ToString() const override {
    std::ostringstream oss;
    oss << Event::ToString() << key << " " << OptionalToString(value) << " ";
    return oss.str();
  }
};

struct PutEvent : public Event {
  int key;
  std::string value;
  std::optional<std::string> old_value;

  PutEvent(int key, std::string value, std::optional<std::string> oldValue)
      : Event(EventType::kPut),
        key(key),
        value(std::move(value)),
        old_value(std::move(oldValue)) {}

  std::string ToString() const override {
    std::ostringstream oss;
    oss << Event::ToString() << key << " " << value << " "
        << OptionalToString(old_value) << " ";
    return oss.str();
  }
};

struct DeleteEvent : public Event {
  int key;
  std::optional<std::string> old_value;

  DeleteEvent(int key, std::optional<std::string> oldValue)
      : Event(EventType::kDelete), key(key), old_value(std::move(oldValue)) {}

  std::string ToString() const override {
    std::ostringstream oss;
    oss << Event::ToString() << key << " " << OptionalToString(old_value)
        << " ";
    return oss.str();
  }
};

struct SnapshotEvent : public Event {
  std::vector<GetEvent> get_events;

  SnapshotEvent() : Event(EventType::kSnapshot) {}

  void Append(int key, const std::string& value) {
    get_events.emplace_back(key, value);
  }

  std::string ToString() const override {
    std::ostringstream oss;
    oss << Event::ToString();

    oss << get_events.size() << " ";
    for (const auto& ge : get_events) {
      oss << ge.ToString() << " ";
    }
    return oss.str();
  }
};

class Trace {
  static const int kInitSize = 1000000;

  std::vector<std::unique_ptr<Event>> events_;
  int thread_id_;
  int seq_ = 0;

 public:
  explicit Trace(int thread_id) : thread_id_(thread_id) {
    events_.reserve(kInitSize);
  }

  void Append(std::unique_ptr<Event> e) {
    e->thread_id = thread_id_;
    e->seq = seq_++;
    events_.push_back(std::move(e));
  }

  std::string ToString() const {
    std::ostringstream oss;
    oss << thread_id_ << " " << seq_ << " ";
    oss << events_.size() << " ";

    for (const auto& event : events_) {
      oss << event->ToString() << " ";
    }
    return oss.str();
  }
};

struct Statistics {
  int threadId;

  int gets = 0;
  int puts = 0;
  int deletes = 0;
  int snapshots = 0;
  int snapshot_gets = 0;
  int snapshot_iters = 0;
  int snapshot_iters_gets = 0;
  std::uint64_t elapsed_milliseconds = 0;

  explicit Statistics(int threadId) : threadId(threadId) {}

  static std::string GetHeader() {
    return "  th |   seconds |    b-op/s |    gets/s    puts/s    dels/s |   "
           " "
           "btch/s  btch-p/s  btch-d/s |   snaps/s  snap-g/s  snap-i/s "
           "snap-ig/s | all-get/s all-put/s all-del/s";
  }

  std::string ToString() const {
    double seconds = 1.0f * elapsed_milliseconds / 1000;
    char buf[200];
    std::snprintf(buf, sizeof(buf),
        "%4d | %9.2f | %9.2f | %9.2f %9.2f %9.2f | %9.2f %9.2f %9.2f | "
        "%9.2f %9.2f %9.2f %9.2f | %9.2f %9.2f %9.2f",
        threadId, seconds,
        (gets + puts + deletes + 0 + 0 + snapshot_gets + snapshot_iters_gets) /
            seconds,
        gets / seconds, puts / seconds, deletes / seconds, 0.0f, 0.0f, 0.0f,
        snapshots / seconds, snapshot_gets / seconds, snapshot_iters / seconds,
        snapshot_iters_gets / seconds,
        (gets + snapshot_gets + snapshot_iters_gets) / seconds,
        (puts + 0) / seconds, (deletes + 0) / seconds);
    return buf;
  }
};

class WorkerThread {
 private:
  int thread_id_;
  SkipVector* db_;
  ScenarioConfiguration conf_;
  std::random_device rd_;
  std::mt19937 mt_;

  Trace trace_;
  Statistics statistics_;
  int seq_num_ = 0;

 public:
  inline static std::atomic<bool> quit;

  WorkerThread(int thread_id, SkipVector* db, ScenarioConfiguration conf)
      : thread_id_(thread_id),
        db_(db),
        conf_(conf),
        mt_(rd_()),
        trace_(thread_id),
        statistics_(thread_id) {}

  const Trace& GetTrace() const { return trace_; }

  const Statistics& getStatistics() const { return statistics_; }

  void operator()() {
    std::cout << "Thread " << thread_id_ << " starting" << std::endl;

    int tsCounter = 0;

    statistics_.elapsed_milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count();

    while (!quit) {
      if (tsCounter % conf_.operations_per_timestamp == 0) {
        auto timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch())
                             .count();
        trace_.Append(std::make_unique<TimestampEvent>(timestamp));
      }

      float n = std::uniform_real_distribution<double>()(mt_);
      std::unique_ptr<Event> e;
      if (n <= conf_.get_frac)
        e = DoGet();
      else if (n <= conf_.get_frac + conf_.put_del_frac)
        e = DoPutDel();
      else
        e = DoSnapshotOps();

      trace_.Append(std::move(e));
      tsCounter++;
    }

    statistics_.elapsed_milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count() -
        statistics_.elapsed_milliseconds;
  }

 private:
  std::unique_ptr<Event> DoGet() {
    int k = std::uniform_int_distribution<int>(0, conf_.keys)(mt_);
    char key[kKeySize], value[kValueSize];
    GenerateKeyFromInt(key, k);
    Status s = db_->Get(key, value);

    auto opt_value = s.Ok() && s.HasValue()
                         ? std::make_optional(std::string(value))
                         : std::nullopt;
    auto e = std::make_unique<GetEvent>(k, opt_value);

    statistics_.gets++;

    return e;
  }

  std::unique_ptr<Event> DoPutDel() {
    int k = std::uniform_int_distribution<int>(0, conf_.keys)(mt_);
    char key[kKeySize], old_value[kValueSize];
    GenerateKeyFromInt(key, k);
    bool performPut = std::uniform_real_distribution<double>()(mt_) <= 0.5f;

    std::unique_ptr<Event> e;
    if (performPut) {
      char value[kValueSize];
      WriteZeroTerminated(value,
          std::to_string(thread_id_) + "_" + std::to_string(seq_num_),
          kValueSize);
      seq_num_++;
      Status s = db_->Put(key, value, old_value);
      std::optional<std::string> opt_old_value =
          s.Ok() && s.HasValue() ? std::make_optional(std::string(old_value))
                                 : std::nullopt;
      statistics_.puts++;

      e = std::make_unique<PutEvent>(k, std::string(value), opt_old_value);
    } else {
      Status s = db_->Delete(key, old_value);
      std::optional<std::string> opt_old_value =
          s.Ok() && s.HasValue() ? std::make_optional(std::string(old_value))
                                 : std::nullopt;
      statistics_.deletes++;

      e = std::make_unique<DeleteEvent>(k, opt_old_value);
    }
    return e;
  }

  std::unique_ptr<Event> DoSnapshotOps() {
    auto e = std::make_unique<SnapshotEvent>();
    auto key_dist = std::uniform_int_distribution<int>(0, conf_.keys);
    auto op_dist = std::uniform_real_distribution<double>();

    statistics_.snapshots++;
    auto* iter = db_->NewIterator();

    for (int i = 0; i < conf_.ops_per_snap; i++) {
      bool simpleGet = op_dist(mt_) <= conf_.gets_per_snap_frac;

      int k = key_dist(mt_);
      char key[kKeySize], value[kValueSize];
      GenerateKeyFromInt(key, k);
      std::string value_str;

      if (simpleGet) {
        iter->Seek(key);
        if (!iter->Valid()) {
          value_str = "nullptr";
        } else {
          std::memcpy(value, iter->Value(), kValueSize);
          value_str = std::string(value);
        }

        statistics_.snapshot_gets++;
        e->Append(k, value_str);
      } else {
        int counter = 0;
        for (iter->Seek(key); iter->Valid() && counter < conf_.snap_iter_size;
             iter->Next()) {
          k = std::stoi(std::string(iter->Key()));
          std::memcpy(value, iter->Value(), kValueSize);
          value_str = std::string(value);
          statistics_.snapshot_iters_gets++;
          e->Append(k, value_str);
          counter++;
        }
      }
    }

    delete iter;
    return e;
  }
};

void run() {
  int threads_num = 4;
  int duration_millis = 2000;

  SkipVector* db = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<
      kValueSize>::Build();

  ScenarioConfiguration conf;

  std::cout << "Starting..." << std::endl;
  WorkerThread::quit.store(false);
  std::vector<std::unique_ptr<WorkerThread>> workers;
  std::vector<std::thread> threads;

  for (int i = 0; i < threads_num; ++i) {
    workers.emplace_back(std::make_unique<WorkerThread>(i, db, conf));
    threads.emplace_back(std::ref(*workers[i]));
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(duration_millis));

  WorkerThread::quit.store(true);

  for (int i = 0; i < threads_num; i++) {
    threads[i].join();
  }

  std::cout << Statistics::GetHeader() << std::endl;
  for (int i = 0; i < threads_num; i++) {
    std::cout << workers[i]->getStatistics().ToString() << std::endl;
  }

  /**************************************/

  std::cout << std::endl;

  std::ofstream file;
  file.open("trace.txt", std::ofstream::out | std::ofstream::trunc);

  file << threads_num << " ";
  for (int i = 0; i < threads_num; ++i) {
    file << workers[i]->GetTrace().ToString() << " ";
  }

  delete db;

  std::cout << "Finished." << std::endl;
}

}  // namespace skipvector

int main(int, char**) { skipvector::run(); }