#pragma once

#include "kernel_structs.hpp"
#include "memoryengine.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace externaltest {

class BlueStacksHelper {
public:
    explicit BlueStacksHelper(MemoryEngine& memory);

    std::optional<TaskSnapshot> FindTask(std::string_view package_name, bool verbose = false);
    std::optional<std::uint64_t> GetTaskCr3(const TaskSnapshot& task, bool verbose = false);
    std::optional<std::uint64_t> GetModuleBase(const TaskSnapshot& task,
                                               std::string_view module_name,
                                               std::size_t map_index = 1,
                                               bool verbose = false);

private:
    bool ReadTask(std::uint64_t task_va, TaskSnapshot& out_task, bool verbose);
    std::string ReadTaskComm(std::uint64_t task_va, bool verbose);
    std::string ReadTaskCmdline(std::uint64_t mm_va, std::uint64_t guest_cr3, bool verbose);
    std::string ReadKernelString(std::uint64_t address, std::size_t max_length, bool verbose);
    std::string ReadDentryName(std::uint64_t dentry_va, bool verbose);
    std::string ReadFileName(std::uint64_t file_va, bool verbose);
    int ScoreTask(const TaskSnapshot& task, std::string_view package_name) const;

    MemoryEngine& memory_;
};

}  // namespace externaltest
