#include "task.h"
#include <algorithm>

namespace nico {

uint32_t Scheduler::createTask(const std::string& name, size_t workSize, int32_t priority, TaskFunc onUpdate,
                               TaskFunc onDestroy) {
    Task t;
    t.name = name;
    t.id = nextId_++;
    t.priority = priority;
    t.state = TaskState::Running;
    t.updateFunc = std::move(onUpdate);
    t.destroyFunc = std::move(onDestroy);
    if (workSize > 0) {
        t.workBuffer.resize(workSize, 0);
    }
    tasks_.push_back(std::move(t));
    dirty_ = true;
    return tasks_.back().id;
}

void Scheduler::deleteTask(uint32_t id) {
    auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const Task& t) { return t.id == id; });
    if (it != tasks_.end()) {
        if (it->destroyFunc) {
            it->destroyFunc(it->work());
        }
        tasks_.erase(it);
    }
}

void Scheduler::deleteAllTasks() {
    for (auto& t : tasks_) {
        if (t.destroyFunc) {
            t.destroyFunc(t.work());
        }
    }
    tasks_.clear();
}

void Scheduler::run() {
    sortIfDirty();

    // Collect dead tasks after iteration
    bool hasDead = false;
    for (auto& t : tasks_) {
        if (t.state == TaskState::Running && t.updateFunc) {
            t.updateFunc(t.work());
        }
        if (t.state == TaskState::Dead) {
            hasDead = true;
        }
    }

    if (hasDead) {
        for (auto it = tasks_.begin(); it != tasks_.end();) {
            if (it->state == TaskState::Dead) {
                if (it->destroyFunc) {
                    it->destroyFunc(it->work());
                }
                it = tasks_.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void Scheduler::runN(int n) {
    for (int i = 0; i < n; ++i) {
        run();
    }
}

void Scheduler::pauseTask(uint32_t id) {
    auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const Task& t) { return t.id == id; });
    if (it != tasks_.end() && it->state == TaskState::Running) {
        it->state = TaskState::Paused;
    }
}

void Scheduler::resumeTask(uint32_t id) {
    auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const Task& t) { return t.id == id; });
    if (it != tasks_.end() && it->state == TaskState::Paused) {
        it->state = TaskState::Running;
    }
}

Task* Scheduler::findTask(const std::string& name) {
    auto it = std::find_if(tasks_.begin(), tasks_.end(), [&name](const Task& t) { return t.name == name; });
    return it != tasks_.end() ? &(*it) : nullptr;
}

void Scheduler::sortIfDirty() {
    if (!dirty_)
        return;
    std::stable_sort(tasks_.begin(), tasks_.end(),
                     [](const Task& a, const Task& b) { return a.priority < b.priority; });
    dirty_ = false;
}

}  // namespace nico
