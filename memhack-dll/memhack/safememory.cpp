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

bool mbi_allows_read(DWORD protect) {
	return (protect & kReadProtect) != 0;
}

const char* mbi_protect_label(DWORD protect) {
	if (protect & PAGE_EXECUTE_READWRITE) {
		return "EXECUTE_READWRITE";
	}
	if (protect & PAGE_EXECUTE_WRITECOPY) {
		return "EXECUTE_WRITECOPY";
	}
	if (protect & PAGE_EXECUTE_READ) {
		return "EXECUTE_READ";
	}
	if (protect & PAGE_READWRITE) {
		return "READWRITE";
	}
	if (protect & PAGE_WRITECOPY) {
		return "WRITECOPY";
	}
	if (protect & PAGE_READONLY) {
		return "READONLY";
	}
	if (protect & PAGE_EXECUTE) {
		return "EXECUTE";
	}
	if (protect & PAGE_NOACCESS) {
		return "NOACCESS";
	}
	return "?";
}

} // namespace

    bool is_mbi_safe(MEMORY_BASIC_INFORMATION& mbi, bool write) {
        // Early exit on most common failure cases
        if (mbi.State != MEM_COMMIT) return false;
        if (write && mbi.Type != MEM_PRIVATE) return false;
        if (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;

        // Check access permissions (write or read-only)
        if (write) {
            return (mbi.Protect & PAGE_READWRITE) != 0;
        }
        return mbi_allows_read(mbi.Protect);
    }

    bool is_access_allowed(void* addr, size_t size, bool write) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(addr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
            return false;
        }

        if (!is_mbi_safe(mbi, write)) {
            return false;
        }

        // Ensure requested size fits inside region
        if ((BYTE*)addr + size > (BYTE*)mbi.BaseAddress + mbi.RegionSize)
            return false;

        return true;
    }

    std::string format_access_denial(void* addr, size_t size, bool write) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(addr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
            return "VirtualQuery failed";
        }
        if (mbi.State != MEM_COMMIT) {
            return "mapping not committed";
        }
        if (write && mbi.Type != MEM_PRIVATE) {
            return "write requires MEM_PRIVATE";
        }
        if (mbi.Protect & PAGE_NOACCESS) {
            return "PAGE_NOACCESS";
        }
        if (mbi.Protect & PAGE_GUARD) {
            return "PAGE_GUARD";
        }
        if (write) {
            if ((mbi.Protect & PAGE_READWRITE) == 0) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "not writable (protect=%s)", mbi_protect_label(mbi.Protect));
                return buf;
            }
        } else if (!mbi_allows_read(mbi.Protect)) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "not readable (protect=%s)", mbi_protect_label(mbi.Protect));
            return buf;
        }
        const auto* begin = static_cast<const BYTE*>(addr);
        const auto* regionEnd = static_cast<const BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
        if (begin + size > regionEnd) {
            return "bytes span past region end";
        }
        return "access denied";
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

            // Private commit only, not MEM_IMAGE/.data or mapped files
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