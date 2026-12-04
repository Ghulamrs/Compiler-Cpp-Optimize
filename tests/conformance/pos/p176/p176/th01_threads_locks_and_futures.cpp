// [thread], [futures], [except.nested], [syserr]: threads and what goes between them. The program's own `go`,
// a variable at namespace scope, is the name of a member function template inside <future>'s packaged_task:
// until 1.76 the variable hid the member there and the header did not compile (lk01 has the rule by itself).
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <exception>
#include <functional>
#include <future>
#include <mutex>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

static std::mutex gate;
static std::recursive_mutex again;
static std::timed_mutex timed;
static std::condition_variable ready;
static std::once_flag once;
static int shared = 0, initialised = 0;
static bool go = false;
thread_local int mine = 0;

void add(int n) {
    for (int i = 0; i < n; ++i) { std::lock_guard<std::mutex> hold(gate); ++shared; }
}
int recurse(int depth) {
    std::lock_guard<std::recursive_mutex> hold(again);
    return depth == 0 ? 0 : 1 + recurse(depth - 1);
}
int square(int x) { return x * x; }
int fail(int) { throw std::runtime_error("from the task"); }
struct Member {
    int base;
    int plus(int x) const { return base + x; }
};

int main() {
    // threads and locks
    std::thread a(add, 20000), b(add, 20000);
    std::thread c([] { add(10000); });
    std::thread moved(std::move(c));
    std::printf("%d %d %d", (int)a.joinable(), (int)c.joinable(), (int)(a.get_id() != b.get_id()));
    a.join(); b.join(); moved.join();
    std::printf(" %d %d %d %d\n", shared, (int)a.joinable(), (int)(std::this_thread::get_id() != std::thread::id()),
                (int)(std::thread::hardware_concurrency() >= 1));
    std::printf("%d", recurse(5));
    {
        std::unique_lock<std::mutex> l(gate, std::defer_lock);
        std::printf(" %d", (int)l.owns_lock());
        l.lock();
        std::printf(" %d %d", (int)l.owns_lock(), (int)gate.try_lock());
        l.unlock();
        std::unique_lock<std::mutex> t(gate, std::try_to_lock);
        std::unique_lock<std::mutex> u(std::move(t));
        std::printf(" %d %d %d", (int)(bool)u, (int)(bool)t, (int)timed.try_lock_for(std::chrono::milliseconds(10)));
        timed.unlock();
    }
    std::mutex m1, m2;
    std::lock(m1, m2);
    std::lock_guard<std::mutex> g1(m1, std::adopt_lock), g2(m2, std::adopt_lock);
    std::printf(" %d\n", std::try_lock(gate, again));
    gate.unlock(); again.unlock();

    // a condition variable, call_once, thread_local
    int produced = 0;
    std::thread waiter([&produced] {
        std::unique_lock<std::mutex> l(gate);
        ready.wait(l, [] { return go; });
        produced = 7;
    });
    { std::lock_guard<std::mutex> l(gate); go = true; }
    ready.notify_all();
    waiter.join();
    std::vector<std::thread> pool;
    for (int i = 0; i < 4; ++i)
        pool.emplace_back([i] {
            std::call_once(once, [] { ++initialised; });
            mine = i + 1;
            std::lock_guard<std::mutex> l(gate);
            shared += mine;
        });
    for (auto &t : pool) t.join();
    {
        std::unique_lock<std::mutex> l(gate);
        const std::cv_status st = ready.wait_for(l, std::chrono::milliseconds(20));
        const bool pred = ready.wait_until(l, std::chrono::steady_clock::now() + std::chrono::milliseconds(20), [] { return false; });
        std::printf("%d %d %d %d %d %d\n", produced, initialised, mine, shared, (int)(st == std::cv_status::timeout), (int)pred);
    }

    // futures
    std::future<int> f1 = std::async(std::launch::async, square, 7);
    std::future<int> f2 = std::async(std::launch::deferred, [](int x) { return x + 1; }, 41);
    std::future<int> f3 = std::async(fail, 0);
    Member mem = { 100 };
    std::future<int> f4 = std::async(&Member::plus, &mem, 5);
    std::printf("%d %d %d %d", (int)f1.valid(), f1.get(), f2.get(), f4.get());
    try { f3.get(); } catch (const std::runtime_error &e) { std::printf(" [%s]", e.what()); }
    std::printf(" %d\n", (int)f1.valid());
    std::promise<std::string> p;
    std::future<std::string> pf = p.get_future();
    std::thread setter([&p] { p.set_value("promised"); });
    const std::future_status status = pf.wait_for(std::chrono::seconds(5));
    std::printf("%d %s", (int)(status == std::future_status::ready), pf.get().c_str());
    setter.join();
    std::promise<int> broken;
    std::future<int> bf = broken.get_future();
    { std::promise<int> gone(std::move(broken)); }
    try { bf.get(); } catch (const std::future_error &e) { std::printf(" %d", (int)(e.code() == std::future_errc::broken_promise)); }
    std::promise<int> twice;
    twice.set_value(1);
    try { twice.set_value(2); } catch (const std::future_error &e) { std::printf(" %d", (int)(e.code() == std::future_errc::promise_already_satisfied)); }
    std::promise<void> done;
    std::shared_future<void> sf = done.get_future().share();
    std::shared_future<void> sf2 = sf;
    done.set_value();
    sf.get(); sf2.get();
    std::printf(" %d\n", (int)sf2.valid());
    std::packaged_task<int(int)> task(square);
    std::future<int> tf = task.get_future();
    std::thread runner(std::move(task), 9);
    runner.join();
    std::packaged_task<int(int)> throwing(fail);
    std::future<int> xf = throwing.get_future();
    throwing(1);
    std::printf("%d %d", tf.get(), (int)task.valid());
    try { xf.get(); } catch (const std::exception &e) { std::printf(" [%s]", e.what()); }
    std::promise<int> ep;
    ep.set_exception(std::make_exception_ptr(std::out_of_range("stored")));
    try { ep.get_future().get(); } catch (const std::out_of_range &e) { std::printf(" [%s]\n", e.what()); }

    // exceptions carried and nested; system_error
    std::exception_ptr kept;
    try { throw std::logic_error("kept"); } catch (...) { kept = std::current_exception(); }
    try { std::rethrow_exception(kept); } catch (const std::logic_error &e) { std::printf("%s", e.what()); }
    try {
        try { throw std::runtime_error("inner"); }
        catch (...) { std::throw_with_nested(std::logic_error("outer")); }
    } catch (const std::logic_error &e) {
        std::printf(" %s", e.what());
        try { std::rethrow_if_nested(e); } catch (const std::runtime_error &in) { std::printf("<%s", in.what()); }
    }
    std::error_code ec = std::make_error_code(std::errc::invalid_argument);
    std::error_condition cond = std::errc::invalid_argument;
    std::system_error se(ec, "context");
    std::printf(" %d %d %d %s %d %d\n", (int)(ec == cond), (int)(bool)ec, (int)(ec.category() == std::generic_category()),
                std::string(se.what()).substr(0, 7).c_str(), (int)(se.code() == ec), (int)(std::error_code() == std::error_code(0, std::system_category())));
    try { std::thread().join(); } catch (const std::system_error &e) { std::printf("%d\n", (int)(e.code() == std::errc::invalid_argument)); }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::this_thread::yield();
    return 0;
}
