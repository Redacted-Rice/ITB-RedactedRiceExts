#include "stdafx.h"
#include "safememory.h"
#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

namespace SafeMemory {

namespace {

const char* mbi_state_name(DWORD state) {
	switch (state) {
	case MEM_COMMIT:
		return "COMMIT";
	case MEM_RESERVE:
		return "RESERVE";
	case MEM_FREE:
		return "FREE";
	default:
		return "UNKNOWN";
	}
}

const char* mbi_type_name(DWORD type) {
	switch (type) {
	case MEM_PRIVATE:
		return "PRIVATE";
	case MEM_IMAGE:
		return "IMAGE";
	case MEM_MAPPED:
		return "MAPPED";
	default:
		return "UNKNOWN";
	}
}

std::string mbi_protect_name(DWORD protect) {
	std::string out;
	if (protect == 0) {
		return "0";
	}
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
	if (protect & PAGE_GUARD) {
		if (!out.empty()) {
			out += '|';
		}
		out += "GUARD";
	}
	if (protect & PAGE_NOCACHE) {
		if (!out.empty()) {
			out += '|';
		}
		out += "NOCACHE";
	}
	return out.empty() ? "?" : out;
}

struct AccessEval {
	bool allowed = false;
	const char* denialCode = nullptr;
	std::string denialDetail;
};

constexpr DWORD kReadProtect = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ
                               | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

constexpr const char* kReadProtectNeedle =
	"READONLY|READWRITE|WRITECOPY|EXECUTE_READ|EXECUTE_READWRITE|EXECUTE_WRITECOPY";

bool mbi_allows_read(DWORD protect) {
	return (protect & kReadProtect) != 0;
}

AccessEval evaluate_access(void* addr, size_t size, bool write) {
	AccessEval out{};
	MEMORY_BASIC_INFORMATION mbi{};
	if (VirtualQuery(addr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
		out.denialCode = "precheck_virtual_query_failed";
		out.denialDetail = "VirtualQuery returned no MEMORY_BASIC_INFORMATION for this address";
		return out;
	}

	// check1 — committed mapping at this address
	if (mbi.State != MEM_COMMIT) {
		out.denialCode = "check1_no_committed_mapping";
		out.denialDetail = std::string("state=") + mbi_state_name(mbi.State) + " (need COMMIT)";
		return out;
	}

	// Write-only gate inside is_mbi_safe (not part of the four read checks).
	if (write && mbi.Type != MEM_PRIVATE) {
		out.denialCode = "write_requires_mem_private";
		out.denialDetail = std::string("type=") + mbi_type_name(mbi.Type);
		return out;
	}

	// check2 — protection not PAGE_NOACCESS / PAGE_GUARD
	if (mbi.Protect & PAGE_NOACCESS) {
		out.denialCode = "check2_page_noaccess";
		out.denialDetail = std::string("protect=") + mbi_protect_name(mbi.Protect);
		return out;
	}
	if (mbi.Protect & PAGE_GUARD) {
		out.denialCode = "check2_page_guard";
		out.denialDetail = std::string("protect=") + mbi_protect_name(mbi.Protect);
		return out;
	}

	// check3 — region allows read (or write when requested)
	if (write) {
		if ((mbi.Protect & PAGE_READWRITE) == 0) {
			out.denialCode = "check3_no_write_permission";
			out.denialDetail = std::string("protect=") + mbi_protect_name(mbi.Protect) + " (need READWRITE)";
			return out;
		}
	} else if (!mbi_allows_read(mbi.Protect)) {
		out.denialCode = "check3_no_read_permission";
		out.denialDetail = std::string("protect=") + mbi_protect_name(mbi.Protect) + " (need " +
		                   kReadProtectNeedle + ")";
		return out;
	}

	// check4 — entire request lies inside this VirtualQuery region
	const auto* begin = static_cast<const BYTE*>(addr);
	const auto* regionEnd = static_cast<const BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
	if (begin + size > regionEnd) {
		const size_t bytesFromAddr =
			(begin < regionEnd) ? static_cast<size_t>(regionEnd - begin) : 0;
		char detail[128];
		std::snprintf(detail, sizeof(detail),
			"request %zu bytes from query@%p but only %zu bytes remain in region ending @%p",
			size, addr, bytesFromAddr, static_cast<const void*>(regionEnd));
		out.denialCode = "check4_bytes_not_wholly_in_region";
		out.denialDetail = detail;
		return out;
	}

	out.allowed = true;
	return out;
}

std::string check1_committed_status(const MEMORY_BASIC_INFORMATION& mbi) {
	if (mbi.State == MEM_COMMIT) {
		return "ok";
	}
	return std::string("FAIL(") + mbi_state_name(mbi.State) + ", need COMMIT)";
}

std::string check2_noaccess_guard_status(const MEMORY_BASIC_INFORMATION& mbi) {
	if (mbi.Protect & PAGE_NOACCESS) {
		return "FAIL(PAGE_NOACCESS)";
	}
	if (mbi.Protect & PAGE_GUARD) {
		return "FAIL(PAGE_GUARD)";
	}
	return "ok";
}

std::string check3_read_or_write_status(const MEMORY_BASIC_INFORMATION& mbi, bool write) {
	if (write) {
		if ((mbi.Protect & PAGE_READWRITE) != 0) {
			return "ok";
		}
		return std::string("FAIL(") + mbi_protect_name(mbi.Protect) + ", need PAGE_READWRITE)";
	}
	if (mbi_allows_read(mbi.Protect)) {
		return "ok";
	}
	return std::string("FAIL(") + mbi_protect_name(mbi.Protect) + ", need " + kReadProtectNeedle + ")";
}

std::string check4_bytes_in_region_status(const MEMORY_BASIC_INFORMATION& mbi, void* addr, size_t size) {
	const auto* begin = static_cast<const BYTE*>(addr);
	const auto* regionEnd = static_cast<const BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
	if (begin + size <= regionEnd) {
		return "ok";
	}
	const size_t bytesFromAddr = (begin < regionEnd) ? static_cast<size_t>(regionEnd - begin) : 0;
	char buf[96];
	std::snprintf(buf, sizeof(buf), "FAIL(need %zu bytes contiguous, %zu available in region)",
		size, bytesFromAddr);
	return buf;
}

std::string format_four_checks(const MEMORY_BASIC_INFORMATION& mbi, void* addr, size_t size, bool write) {
	std::ostringstream os;
	os << "checks{";
	os << "1_committed_mapping=" << check1_committed_status(mbi) << "; ";
	os << "2_not_NOACCESS_or_GUARD=" << check2_noaccess_guard_status(mbi) << "; ";
	os << (write ? "3_write_allowed=" : "3_read_allowed=") << check3_read_or_write_status(mbi, write)
	   << "; ";
	os << "4_all_bytes_in_region=" << check4_bytes_in_region_status(mbi, addr, size);
	os << "}";
	return os.str();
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
        return evaluate_access(addr, size, write).allowed;
    }

    std::string format_access_denial(void* addr, size_t size, bool write) {
    	char addrBuf[24];
    	std::snprintf(addrBuf, sizeof(addrBuf), "0x%X", static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(addr)));

    	const AccessEval eval = evaluate_access(addr, size, write);

    	MEMORY_BASIC_INFORMATION mbi{};
    	const bool hasMbi = VirtualQuery(addr, &mbi, sizeof(mbi)) == sizeof(mbi);

    	std::ostringstream os;
    	os << "query@" << addrBuf << " want=" << (write ? "write" : "read") << " bytes=" << size << " ";
    	if (hasMbi) {
    		os << "mbi{base=0x" << std::hex << static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(mbi.BaseAddress))
    		   << " size=0x" << mbi.RegionSize << std::dec << " state=" << mbi_state_name(mbi.State) << " type="
    		   << mbi_type_name(mbi.Type) << " protect=0x" << std::hex << mbi.Protect << std::dec << " ("
    		   << mbi_protect_name(mbi.Protect) << ")} ";
    		os << format_four_checks(mbi, addr, size, write);
    	} else {
    		os << "mbi{(unavailable)} checks{skipped: VirtualQuery failed}";
    	}
    	if (!eval.allowed && eval.denialCode) {
    		os << " first_fail=" << eval.denialCode;
    		if (!eval.denialDetail.empty()) {
    			os << " (" << eval.denialDetail << ")";
    		}
    	}
    	return os.str();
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

            if (is_mbi_safe(mbi, write)) {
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