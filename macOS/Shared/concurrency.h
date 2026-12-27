#pragma once
// ============================================================================
// 平台并发能力抽象层
// ----------------------------------------------------------------------------
// 线程模型按平台自动判定：
//     __EMSCRIPTEN__（微信小游戏 / 浏览器 wasm） -> 单线程分治
//     Windows / Android / OHOS / iOS             -> 多线程
// 特殊移植平台仍可用 SMS_NO_THREADS 强制切换为单线程版本：
//   1. mutex / shared_mutex / condition_variable 整体替换为空实现，
//      原有 lock_guard / unique_lock / shared_lock / lock() 的写法保持不变；
//   2. 原本常驻后台线程的任务（面合并、字形加载、存档、寻路）
//      改由主线程每帧按时间预算推进（见各家的 tick() / frame_tick()）；
//   3. 原本临时起线程执行的离散任务（如 /fill）改由 run_background()
//      就地执行，调用处语义不变。
// 两种版本共用同一套业务代码，差异只集中在本文件与少量 *_tick() 入口。
// ============================================================================
//#define SMS_NO_THREADS
#if defined(__EMSCRIPTEN__) || defined(SMS_NO_THREADS)
#  define SMS_MULTI_THREAD 0
#else
#  define SMS_MULTI_THREAD 1
#endif

#include <chrono>
#include <utility>

// 锁类型容器（lock_guard / unique_lock / shared_lock）由标准库提供，
// 单线程版本也保留这两个头，只是不再使用 std::mutex / std::shared_mutex 本体。
#include <mutex>
#include <shared_mutex>
#if SMS_MULTI_THREAD || defined(SMS_IOS) || defined(SMS_MACOS)
#  include <condition_variable>
#endif
#if SMS_MULTI_THREAD
#  include <thread>
#endif
#if !defined(SMS_IOS) && !defined(SMS_MACOS)
#  include <semaphore>
#endif

namespace sms {

#if defined(SMS_IOS) || defined(SMS_MACOS)
// iOS 13 的 libc++ 没有 C++20 信号量所依赖的原子等待函数。
template<int Max>
class semaphore {
    std::mutex lock_;
    std::condition_variable changed_;
    int count_;
public:
    explicit semaphore(int count) : count_(count) {}
    void release(int n = 1) {
        {
            std::lock_guard guard(lock_);
            count_ += n;
        }
        changed_.notify_all();
    }
    void acquire() {
        std::unique_lock guard(lock_);
        changed_.wait(guard, [&]{ return count_ > 0; });
        --count_;
    }
    template<class Rep, class Period>
    bool try_acquire_for(std::chrono::duration<Rep, Period> delay) {
        std::unique_lock guard(lock_);
        if (!changed_.wait_for(guard, delay, [&]{ return count_ > 0; })) return false;
        --count_;
        return true;
    }
    bool try_acquire() { return try_acquire_for(std::chrono::seconds::zero()); }
};
#else
template<int Max>
using semaphore = std::counting_semaphore<Max>;
#endif

#if SMS_MULTI_THREAD
using mutex = std::mutex;
using recursive_mutex = std::recursive_mutex;
using shared_mutex = std::shared_mutex;
using condition_variable = std::condition_variable;

/// 把一个任务交给后台线程执行（分离式，调用方不等待）
template<class Fn, class... Args>
inline void run_background(Fn&& fn, Args&&... args) {
    std::thread(std::forward<Fn>(fn), std::forward<Args>(args)...).detach();
}

#else

/// 空实现互斥量：单线程下临界区退化为普通顺序执行
struct null_mutex {
    void lock() {}
    void unlock() {}
    bool try_lock() { return true; }
};

/// 空实现读写锁：读写语义在单线程下没有区别
struct null_shared_mutex {
    void lock() {}
    void unlock() {}
    bool try_lock() { return true; }
    void lock_shared() {}
    void unlock_shared() {}
    bool try_lock_shared() { return true; }
};

/// 空实现条件变量：单线程下不存在等待，wait 立即返回
struct null_condition_variable {
    void notify_one() noexcept {}
    void notify_all() noexcept {}
    template<class Lock> void wait(Lock&) {}
    template<class Lock, class Pred> void wait(Lock&, Pred&&) {}
    template<class Lock, class Rep, class Period>
    bool wait_for(Lock&, const std::chrono::duration<Rep, Period>&) { return false; }
    template<class Lock, class Clock, class Duration>
    bool wait_until(Lock&, const std::chrono::time_point<Clock, Duration>&) { return false; }
};

using mutex = null_mutex;
using recursive_mutex = null_mutex;
using shared_mutex = null_shared_mutex;
using condition_variable = null_condition_variable;

/// 单线程：直接在当前线程完成，调用方无需关心线程模型
template<class Fn, class... Args>
inline void run_background(Fn&& fn, Args&&... args) {
    std::forward<Fn>(fn)(std::forward<Args>(args)...);
}

#endif

} // namespace sms

// 说明：这里刻意不把类型提升到全局命名空间。
// 使用处统一写成 sms::mutex / sms::shared_mutex / sms::condition_variable，
// 避免与 "using namespace std" 引入的 std::mutex 同名冲突（MSVC C2872）。
using sms::run_background;
