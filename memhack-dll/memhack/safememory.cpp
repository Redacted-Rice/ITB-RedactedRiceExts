#include "stdafx.h"
#include "safememory.h"
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

namespace SafeMemory {

namespace {

constexpr DWORD kReadProtect = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ
                               | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

constexpr DWORD kWriteProtect = PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE
                                | PAGE_EXECUTE_WRITECOPY;

bool mbi_allows_read(DWORD protect) {
	return (protect & kReadProtect) != 0;
}

bool mbi_allows_write(DWORD protect) {
	return (protect & kWriteProtect) != 0;
}

bool mbi_may_execute(DWORD protect) {
	return (protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

std::string mbi_protect_name(DWORD protect) {
	if (protect == 0) {
		return "0";
	}
	std::string out;
	auto add = [&](DWORD flag, const char* name) {
		if (protect & flag) {
			if (!out.empty()) {
				out += '|';
			}
			out += name;
		}
	};
	add(PAGE_NOACCESS, "NOACCESS");
	add(PAGE_READONLY, "READONLY");
	add(PAGE_READWRITE, "READWRITE");
	add(PAGE_WRITECOPY, "WRITECOPY");
	add(PAGE_EXECUTE, "EXECUTE");
	add(PAGE_EXECUTE_READ, "EXECUTE_READ");
	add(PAGE_EXECUTE_READWRITE, "EXECUTE_READWRITE");
	add(PAGE_EXECUTE_WRITECOPY, "EXECUTE_WRITECOPY");
	add(PAGE_GUARD, "GUARD");
	add(PAGE_NOCACHE, "NOCACHE");
	return out.empty() ? "?" : out;
}

struct AccessEval {
	bool allowed = false;
	std::string denial;
};

AccessEval evaluate_access(void* addr, size_t size, bool write) {
	AccessEval out{};
	MEMORY_BASIC_INFORMATION mbi{};
	if (VirtualQuery(addr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
		out.denial = "VirtualQuery failed";
		return out;
	}
	if (mbi.State != MEM_COMMIT) {
		out.denial = "mapping not committed";
		return out;
	}
	if (mbi.Protect & PAGE_NOACCESS) {
		out.denial = "PAGE_NOACCESS";
		return out;
	}
	if (mbi.Protect & PAGE_GUARD) {
		out.denial = "PAGE_GUARD";
		return out;
	}
	if (write) {
		if (!mbi_allows_write(mbi.Protect)) {
			char buf[96];
			std::snprintf(buf, sizeof(buf), "not writable (protect=%s)", mbi_protect_name(mbi.Protect).c_str());
			out.denial = buf;
			return out;
		}
	} else if (!mbi_allows_read(mbi.Protect)) {
		char buf[96];
		std::snprintf(buf, sizeof(buf), "not readable (protect=%s)", mbi_protect_name(mbi.Protect).c_str());
		out.denial = buf;
		return out;
	}
	const auto* begin = static_cast<const BYTE*>(addr);
	const auto* regionEnd = static_cast<const BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
	if (begin + size > regionEnd) {
		out.denial = "bytes span past region end";
		return out;
	}
	out.allowed = true;
	return out;
}

} // namespace

    bool is_mbi_safe(MEMORY_BASIC_INFORMATION& mbi, bool write) {
        // Early exit on most common failure cases
        if (mbi.State != MEM_COMMIT) return false;
        if (write && mbi.Type != MEM_PRIVATE) return false;
        if (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;

        // Check access permissions (write or read-only)
        if (write) {
            return mbi_allows_write(mbi.Protect);
        }
        return mbi_allows_read(mbi.Protect);
    }

    bool is_access_allowed(void* addr, size_t size, bool write) {
        return evaluate_access(addr, size, write).allowed;
    }

    std::string format_access_denial(void* addr, size_t size, bool write) {
        const AccessEval eval = evaluate_access(addr, size, write);
        if (eval.allowed) {
            return {};
        }
        return eval.denial.empty() ? "access denied" : eval.denial;
    }

    bool write_bytes(void* addr, size_t size, const void* src) {
        if (!addr || !src || size == 0) {
            return false;
        }

        auto perform_copy = [&]() -> bool {
            std::memcpy(addr, src, size);
            return std::memcmp(addr, src, size) == 0;
        };

        if (is_access_allowed(addr, size, true)) {
            if (!perform_copy()) {
                return false;
            }
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(addr, &mbi, sizeof(mbi)) == sizeof(mbi) && mbi_may_execute(mbi.Protect)) {
                FlushInstructionCache(GetCurrentProcess(), addr, size);
            }
            return true;
        }

        if (!is_access_allowed(addr, size, false)) {
            return false;
        }

        MEMORY_BASIC_INFORMATION mbiBefore{};
        if (VirtualQuery(addr, &mbiBefore, sizeof(mbiBefore)) != sizeof(mbiBefore)) {
            return false;
        }
        const bool flushIc = mbi_may_execute(mbiBefore.Protect);

        DWORD previous = 0;
        if (!VirtualProtect(addr, size, PAGE_EXECUTE_READWRITE, &previous)) {
            return false;
        }

        const bool allowed = is_access_allowed(addr, size, true);
        const bool copied = allowed && perform_copy();

        DWORD ignored = 0;
        VirtualProtect(addr, size, previous, &ignored);
        if (!copied) {
            return false;
        }
        if (flushIc) {
            FlushInstructionCache(GetCurrentProcess(), addr, size);
        }
        return true;
    }

    size_t get_accessible_size(void* addr, size_t requested_size, bool write) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(addr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
            return 0;
        }

        if (!is_mbi_safe(mbi, write)) {
            return 0;
        }

        // Calculate how many bytes are accessible from addr to end of region
        BYTE* region_end = (BYTE*)mbi.BaseAddress + mbi.RegionSize;
        BYTE* addr_bytes = (BYTE*)addr;

        // If addr is beyond region, return 0
        if (addr_bytes >= region_end) {
            return 0;
        }
        size_t available = region_end - addr_bytes;

        // Return the smaller of requested_size or available
        return (requested_size < available) ? requested_size : available;
    }

    std::vector<Region> get_heap_regions(bool write) {
        std::vector<Region> out;
        SYSTEM_INFO si;
        GetSystemInfo(&si);

        // For 32-bit Into the Breach: user space typically up to ~0x7FFE0000
        uintptr_t addr = (uintptr_t)si.lpMinimumApplicationAddress;
        uintptr_t end = (uintptr_t)si.lpMaximumApplicationAddress;

        while (addr < end) {
            MEMORY_BASIC_INFORMATION mbi{};
            SIZE_T r = VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi));
            if (r != sizeof(mbi)) break;

            if (mbi.Type == MEM_PRIVATE && is_mbi_safe(mbi, write)) {
                out.push_back({
                    (uintptr_t)mbi.BaseAddress,
                    (size_t)mbi.RegionSize,
                    });
            }
            addr = (uintptr_t)mbi.BaseAddress + (uintptr_t)mbi.RegionSize;
        }
        return out;
    }
}