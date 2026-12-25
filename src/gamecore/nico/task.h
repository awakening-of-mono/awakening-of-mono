#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nico {

using TaskFunc = std::function<void(void* work)>;

enum class TaskState : uint8_t {
    Idle,
    Running,
    Paused,
    Dead,
};

struct Task {
    std::string name;
    TaskFunc entryFunc;
    TaskFunc updateFunc;
    TaskFunc destroyFunc;
    std::vector<uint8_t> workBuffer;
    int32_t priority = 0;  // lower = runs first (original: 1-11)
    TaskState state = TaskState::Idle;
    uint32_t id = 0;

    void* work() { return workBuffer.empty() ? nullptr : workBuffer.data(); }
};

class Scheduler {
public:
    // Create a task with a name, work buffer size, and priority.
    // Returns task ID (0 = failure).
    uint32_t createTask(const std::string& name, size_t workSize, int32_t priority, TaskFunc onUpdate,
                        TaskFunc onDestroy = nullptr);

    // Remove a task by ID.
    void deleteTask(uint32_t id);

    // Remove all tasks.
    void deleteAllTasks();

    // Tick all active tasks once (called once per frame).
    void run();

    // Tick all active tasks N times.
    void runN(int n);

    // Pause / resume a task.
    void pauseTask(uint32_t id);
    void resumeTask(uint32_t id);

    // Find a task by name (returns nullptr if not found).
    Task* findTask(const std::string& name);

    // Get task count.
    size_t taskCount() const { return tasks_.size(); }

private:
    std::vector<Task> tasks_;
    uint32_t nextId_ = 1;
    bool dirty_ = false;  // needs re-sort

    void sortIfDirty();
};

}  // namespace nico
