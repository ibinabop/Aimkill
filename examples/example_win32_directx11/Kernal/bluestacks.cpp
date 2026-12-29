#include "pch.h"

#include "bluestacks.hpp"

#include <algorithm>
#include <iostream>

namespace externaltest {
namespace {

constexpr std::uint64_t kVmaVmStart = 0x0;
constexpr std::uint64_t kVmaVmNext = 0x10;
constexpr std::uint64_t kVmaVmFile = 0xA0;
constexpr std::size_t kMaxTasks = 4096;
constexpr std::size_t kMaxVmas = 8192;

void LogVerbose(bool verbose, const std::string& message) {
    if (verbose) {
        std::cout << message << '\n';
    }
}

}  // namespace

BlueStacksHelper::BlueStacksHelper(MemoryEngine& memory) : memory_(memory) {
}

std::optional<TaskSnapshot> BlueStacksHelper::FindTask(std::string_view package_name, bool verbose) {
    const auto init_tasks_head = kInitTaskGuestVa + offsetof(GuestTaskStruct, tasks);

    std::uint64_t init_tasks_next = 0;
    std::uint64_t init_tasks_prev = 0;
    if (!memory_.ReadGuestKernelObject(init_tasks_head + offsetof(GuestListHead, next), init_tasks_next, verbose) ||
        !memory_.ReadGuestKernelObject(init_tasks_head + offsetof(GuestListHead, prev), init_tasks_prev, verbose)) {
        return std::nullopt;
    }

    std::vector<std::uint64_t> seen_heads;
    TaskSnapshot best_task{};
    int best_score = 0;

    auto walk = [&](std::uint64_t start_head, bool reverse) {
        std::uint64_t current_head = start_head;
        while (current_head != 0 && current_head != init_tasks_head && seen_heads.size() < kMaxTasks) {
            if (current_head < offsetof(GuestTaskStruct, tasks)) {
                break;
            }
            if (std::find(seen_heads.begin(), seen_heads.end(), current_head) != seen_heads.end()) {
                break;
            }

            seen_heads.push_back(current_head);

            TaskSnapshot current_task{};
            if (ReadTask(current_head - offsetof(GuestTaskStruct, tasks), current_task, verbose) &&
                current_task.mm != 0 &&
                IsLikelyGuestKernelPointer(current_task.mm)) {
                const auto current_score = ScoreTask(current_task, package_name);
                if (current_score > best_score) {
                    LogVerbose(verbose,
                               "[bstk] best task pid=" + std::to_string(current_task.pid) +
                                   " score=" + std::to_string(current_score) +
                                   " comm=" + current_task.comm +
                                   " cmdline=" + current_task.cmdline);
                    best_score = current_score;
                    best_task = current_task;
                }
            }

            const std::uint64_t next_head = reverse ? current_task.tasks_prev : current_task.tasks_next;
            if (next_head == 0 || next_head == current_head) {
                break;
            }
            current_head = next_head;
        }
    };

    walk(init_tasks_next, false);
    walk(init_tasks_prev, true);

    if (best_score <= 0) {
        return std::nullopt;
    }
    return best_task;
}

std::optional<std::uint64_t> BlueStacksHelper::GetTaskCr3(const TaskSnapshot& task, bool verbose) {
    if (task.mm == 0 || !IsLikelyGuestKernelPointer(task.mm)) {
        return std::nullopt;
    }
    return memory_.ReadMmCr3Exact(task.mm, verbose);
}

std::optional<std::uint64_t> BlueStacksHelper::GetModuleBase(const TaskSnapshot& task,
                                                             std::string_view module_name,
                                                             std::size_t map_index,
                                                             bool verbose) {
    if (task.mm == 0 || map_index == 0) {
        return std::nullopt;
    }

    std::uint64_t current_vma = 0;
    if (!memory_.ReadGuestKernelObject(task.mm + offsetof(GuestMmStruct, mmap), current_vma, verbose)) {
        return std::nullopt;
    }

    std::vector<std::uint64_t> seen_vmas;
    std::vector<std::uint64_t> module_bases;
    std::uint64_t matched_file = 0;

    while (current_vma != 0 && seen_vmas.size() < kMaxVmas) {
        if (std::find(seen_vmas.begin(), seen_vmas.end(), current_vma) != seen_vmas.end()) {
            break;
        }
        seen_vmas.push_back(current_vma);

        std::uint64_t vm_start = 0;
        std::uint64_t vm_next = 0;
        std::uint64_t vm_file = 0;
        if (!memory_.ReadGuestKernelObject(current_vma + kVmaVmStart, vm_start, verbose) ||
            !memory_.ReadGuestKernelObject(current_vma + kVmaVmNext, vm_next, verbose) ||
            !memory_.ReadGuestKernelObject(current_vma + kVmaVmFile, vm_file, verbose)) {
            break;
        }

        if (vm_file != 0) {
            const auto file_name = ReadFileName(vm_file, verbose);
            const bool file_match = MatchesLibraryFilter(file_name, module_name);
            if (file_match && matched_file == 0) {
                matched_file = vm_file;
            }

            if (file_match || (matched_file != 0 && vm_file == matched_file)) {
                if (std::find(module_bases.begin(), module_bases.end(), vm_start) == module_bases.end()) {
                    module_bases.push_back(vm_start);
                }
            }
        }

        if (vm_next == 0 || vm_next == current_vma) {
            break;
        }
        current_vma = vm_next;
    }

    if (module_bases.size() < map_index) {
        return std::nullopt;
    }

    std::sort(module_bases.begin(), module_bases.end());
    return module_bases[map_index - 1];
}

bool BlueStacksHelper::ReadTask(std::uint64_t task_va, TaskSnapshot& out_task, bool verbose) {
    out_task = {};
    out_task.task_va = task_va;

    if (!memory_.ReadGuestKernelObject(task_va + offsetof(GuestTaskStruct, tasks) + offsetof(GuestListHead, next), out_task.tasks_next, verbose) ||
        !memory_.ReadGuestKernelObject(task_va + offsetof(GuestTaskStruct, tasks) + offsetof(GuestListHead, prev), out_task.tasks_prev, verbose) ||
        !memory_.ReadGuestKernelObject(task_va + offsetof(GuestTaskStruct, mm), out_task.mm, verbose) ||
        !memory_.ReadGuestKernelObject(task_va + offsetof(GuestTaskStruct, active_mm), out_task.active_mm, verbose) ||
        !memory_.ReadGuestKernelObject(task_va + offsetof(GuestTaskStruct, pid), out_task.pid, verbose) ||
        !memory_.ReadGuestKernelObject(task_va + offsetof(GuestTaskStruct, tgid), out_task.tgid, verbose)) {
        return false;
    }

    out_task.comm = ReadTaskComm(task_va, verbose);
    if (out_task.comm.empty()) {
        return false;
    }

    if (out_task.mm != 0 && IsLikelyGuestKernelPointer(out_task.mm)) {
        const auto cr3 = GetTaskCr3(out_task, verbose);
        if (cr3.has_value()) {
            out_task.cmdline = ReadTaskCmdline(out_task.mm, *cr3, verbose);
        }
    }
    return true;
}

std::string BlueStacksHelper::ReadTaskComm(std::uint64_t task_va, bool verbose) {
    char comm[16]{};
    if (!memory_.ReadGuestKernelBytes(task_va + offsetof(GuestTaskStruct, comm), comm, sizeof(comm), verbose)) {
        return {};
    }
    return SanitizeGuestString(std::string(comm, BoundedStrLen(comm, sizeof(comm))));
}

std::string BlueStacksHelper::ReadTaskCmdline(std::uint64_t mm_va, std::uint64_t guest_cr3, bool verbose) {
    std::uint64_t arg_start = 0;
    std::uint64_t arg_end = 0;
    if (!memory_.ReadGuestKernelObject(mm_va + offsetof(GuestMmStruct, arg_start), arg_start, verbose) ||
        !memory_.ReadGuestKernelObject(mm_va + offsetof(GuestMmStruct, arg_end), arg_end, verbose) ||
        arg_start == 0 || arg_end == 0 || arg_end <= arg_start) {
        return {};
    }

    auto span = arg_end - arg_start;
    if (span > 0x2000ULL) {
        span = 0x2000ULL;
    }
    if (span == 0) {
        return {};
    }

    std::vector<char> data(static_cast<std::size_t>(span), '\0');
    if (!memory_.ReadGuestUserBytesByCr3(guest_cr3, arg_start, data.data(), data.size(), verbose)) {
        return {};
    }

    return SanitizeGuestString(std::string(data.data(), BoundedStrLen(data.data(), data.size())));
}

std::string BlueStacksHelper::ReadKernelString(std::uint64_t address, std::size_t max_length, bool verbose) {
    if (address == 0 || max_length == 0) {
        return {};
    }

    std::vector<char> data(max_length + 1, '\0');
    if (!memory_.ReadGuestKernelBytes(address, data.data(), max_length, verbose)) {
        return {};
    }
    return SanitizeGuestString(std::string(data.data(), BoundedStrLen(data.data(), max_length)));
}

std::string BlueStacksHelper::ReadDentryName(std::uint64_t dentry_va, bool verbose) {
    GuestDentry dentry{};
    if (!memory_.ReadGuestKernelObject(dentry_va, dentry, verbose)) {
        return {};
    }

    if (dentry.d_name.len > 0 && dentry.d_name.len <= 256 && dentry.d_name.name != 0) {
        const auto exact_name = ReadKernelString(dentry.d_name.name, dentry.d_name.len, verbose);
        if (!exact_name.empty()) {
            return exact_name;
        }
    }

    return SanitizeGuestString(std::string(dentry.d_iname, BoundedStrLen(dentry.d_iname, sizeof(dentry.d_iname))));
}

std::string BlueStacksHelper::ReadFileName(std::uint64_t file_va, bool verbose) {
    GuestFile file{};
    if (!memory_.ReadGuestKernelObject(file_va, file, verbose) || file.f_path.dentry == 0) {
        return {};
    }

    return ReadDentryName(file.f_path.dentry, verbose);
}

int BlueStacksHelper::ScoreTask(const TaskSnapshot& task, std::string_view package_name) const {
    if (package_name.empty()) {
        return 1;
    }

    int score = 0;
    if (!task.cmdline.empty()) {
        if (EqualsCaseInsensitive(task.cmdline, package_name)) {
            score = (std::max)(score, 100);
        } else if (ContainsCaseInsensitive(task.cmdline, package_name)) {
            score = (std::max)(score, 90);
        } else if (ContainsCaseInsensitive(package_name, task.cmdline)) {
            score = (std::max)(score, 80);
        }
    }

    if (EqualsCaseInsensitive(task.comm, package_name)) {
        score = (std::max)(score, 60);
    } else if (MatchesTaskCommFilter(task.comm, package_name)) {
        score = (std::max)(score, 50);
    }

    if (task.pid == task.tgid && score > 0) {
        ++score;
    }
    return score;
}

}  // namespace externaltest
