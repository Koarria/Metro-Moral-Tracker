#pragma once
#include "tracker_core.h"
#include <map>
#include <optional>
#include <memory>
namespace tracker {
const std::vector<Task>& tasks_for(const std::string& level);
std::string normalize_level(std::string);
class TaskReader {
    struct Impl;
    std::unique_ptr<Impl> p;
public:
    TaskReader();
    ~TaskReader();
    void reset();
    TaskResult update(Memory&,Addr,const Snapshot&,std::uint64_t now_ms);
};
}
