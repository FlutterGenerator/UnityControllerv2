#ifndef MAIN_THREAD_H
#define MAIN_THREAD_H
#include <functional>
#include <mutex>
#include <vector>

// Unity API вызывается только из главного потока Unity.
// Поток отрисовки читает готовые данные и ставит задачи в очередь.
namespace MAIN {
    static std::recursive_mutex lock; // общий замок для двух потоков
    static std::vector<std::function<void()>> tasks;

    static void post(std::function<void()> task) {
        std::lock_guard<std::recursive_mutex> g(lock);
        tasks.push_back(std::move(task));
    }

    static void run() {
        std::vector<std::function<void()>> now;
        now.swap(tasks);
        for (auto &task : now) task();
    }
}
#endif
