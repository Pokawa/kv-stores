#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <map/map.h>
#include "structure_factory.h"

namespace benchmark {

    typedef std::int64_t key_t;
    typedef std::int64_t value_t;
    typedef map::imap<key_t, value_t> database;

    struct scenario {
        std::string map_name = "fine_skipvector";
        int threads = 4;
        int duration = 15000;
        int get_percent = 50;
        int put_percent = 30;
        key_t keys = 150;
        int verbose = 0;
    };

    struct Statistics {
        int threadId;
        int gets = 0;
        int puts = 0;
        int deletes = 0;
        std::uint64_t elapsed_milliseconds = 0;

        explicit Statistics(int threadId) : threadId(threadId) {}

        static std::string GetHeader() {
            return "  th |   seconds |      op/s |    gets/s    puts/s    dels/s |";
        }

        [[nodiscard]] std::string ToString() const {
            double seconds = static_cast<double>(elapsed_milliseconds) / 1000;
            char buf[200];
            std::snprintf(buf, sizeof(buf),
                          "%4d | %9.2f | %9.2f | %9.2f %9.2f %9.2f |",
                          threadId, seconds, (gets + puts + deletes) / seconds,
                          gets / seconds, puts / seconds, deletes / seconds);
            return buf;
        }
    };

    class worker_thread {
    private:
        int thread_id_;
        database* db_;
        scenario conf_;
        std::random_device rd_;
        std::mt19937 mt_;
        Statistics statistics_;

    public:
        inline static std::atomic_bool quit;

        worker_thread(int thread_id, database *db, scenario conf)
                : thread_id_(thread_id),
                  db_(db),
                  conf_(std::move(conf)),
                  mt_(rd_()),
                  statistics_(thread_id) {}

        [[nodiscard]] const Statistics &getStatistics() const { return statistics_; }

        [[nodiscard]] value_t getRandomValue() {
//            auto dist = std::uniform_int_distribution<std::int8_t>();
//
//            value_t value;
//            for (auto& cell : value) {
//                cell = dist(mt_);
//            }
//            return value;

            return std::uniform_int_distribution<value_t>(0, std::numeric_limits<value_t>::max())(mt_);
        }

        void operator()() {
            db_->init_thread(thread_id_);

            if (conf_.verbose > 1)
                std::cout << "Thread " << thread_id_ << " started" << std::endl;

            statistics_.elapsed_milliseconds =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();

            while (!quit) {
                auto randomFrac = std::uniform_int_distribution<int>(0, 100)(mt_);
                auto performGet = randomFrac <= conf_.get_percent;
                auto performPut = randomFrac > 100 - conf_.put_percent;
                auto performDelete = !performGet && !performPut;

                auto key = std::uniform_int_distribution<key_t>(1, conf_.keys + 1)(mt_);

                if (performGet) {
                    statistics_.gets++;
                    db_->get(key);
                }

                if (performPut) {
                    statistics_.puts++;
                    auto value = getRandomValue();
                    db_->put(key, value);
                }

                if (performDelete) {
                    statistics_.deletes++;
                    db_->remove(key);
                }
            }

            statistics_.elapsed_milliseconds =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count() -
                    statistics_.elapsed_milliseconds;
            if (conf_.verbose > 1)
                std::cout << "Thread " << thread_id_ << " finished" << std::endl;
        }
    };

    class concurrent_benchmark {
    private:
        scenario conf;
        std::unique_ptr<database> db;
        std::vector<std::unique_ptr<worker_thread>> workers;
        std::vector<std::thread> threads;


    public:
        explicit concurrent_benchmark(scenario conf_) : conf(std::move(conf_)) {
            map_factory<key_t, value_t, 8, 10> factory{-1, -1, -2, static_cast<std::size_t>(conf.threads)};
            db.reset(factory.create(conf.map_name));
        }

        void run() {
            worker_thread::quit = false;

            if (conf.get_percent == 100) {
                std::random_device rd;
                std::mt19937 mt{rd()};
                std::uniform_int_distribution<value_t> dist(0, std::numeric_limits<value_t>::max());
                for (key_t key = 1; key < conf.keys + 1; ++key)
                    db->put(key, dist(mt));
            }

            for (int i = 0; i < conf.threads; ++i) {
                workers.emplace_back(std::make_unique<worker_thread>(i, db.get(), conf));
                threads.emplace_back(std::ref(*workers[i]));
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(conf.duration));
            worker_thread::quit = true;

            for (auto & thread : threads)
                thread.join();
        }

        void print_statistics() {
            if (conf.verbose > 0)
                std::printf("SCENARIO: map %s | threads %d | duration %dms | get percent %d | put percent %d | keys %lu\n",
                        conf.map_name.c_str(), conf.threads, conf.duration, conf.get_percent, conf.put_percent, conf.keys);

            if (conf.verbose > 1) {
                std::cout << Statistics::GetHeader() << std::endl;
                for (auto &worker: workers)
                    std::cout << worker->getStatistics().ToString() << std::endl;
            }

            if (conf.verbose == 0) {
                std::uint64_t sum = 0;
                for (auto &worker: workers) {
                    auto stats = worker->getStatistics();
                    sum += stats.gets + stats.puts + stats.deletes;
                }
                double seconds = static_cast<double>(conf.duration) / 1000;
                std::uint64_t ops = sum / seconds;
                std::cout << ops << std::endl;
            }
        }
    };
}


int main(int argc, char ** argv) {
    benchmark::scenario configuration;

    for (int i = 0; i < argc; ++i) {
        benchmark::key_t k;

        int n;
        char map_name[100];
        char junk;

        if (sscanf(argv[i], "--keys=%lu", &k) == 1) {
            configuration.keys = k;
        } else if (sscanf(argv[i], "--gets=%d", &n) == 1) {
            configuration.get_percent = n;
        } else if (sscanf(argv[i], "--puts=%d", &n) == 1) {
            configuration.put_percent = n;
        } else if (sscanf(argv[i], "--threads=%d", &n) == 1) {
            configuration.threads = n;
        } else if (sscanf(argv[i], "--duration=%d", &n) == 1) {
            configuration.duration = n;
        } else if (sscanf(argv[i], "--verbose=%d", &n) == 1) {
            configuration.verbose = n;
        } else if (sscanf(argv[i], "--map=%s", map_name) == 1) {
            configuration.map_name = map_name;
        }

    }

    benchmark::concurrent_benchmark bench(configuration);
    bench.run();
    bench.print_statistics();
}
