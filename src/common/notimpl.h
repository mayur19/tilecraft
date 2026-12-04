// Unbuilt parts of the engine throw NotImplemented with the ID of the task in
// docs/TASKS.md that will build them. Runners count these as blocked.
#pragma once
#include <stdexcept>
#include <string>

namespace tc {

class NotImplemented : public std::runtime_error {
 public:
  NotImplemented(std::string task, const std::string& what)
      : std::runtime_error("not implemented: " + what + " (" + task + ")"), task_(std::move(task)) {}
  const std::string& task() const { return task_; }

 private:
  std::string task_;
};

[[noreturn]] inline void not_implemented(const char* task, const char* what) {
  throw NotImplemented(task, what);
}

}  // namespace tc
