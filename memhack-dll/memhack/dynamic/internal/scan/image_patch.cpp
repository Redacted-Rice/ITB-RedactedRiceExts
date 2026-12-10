#include "stdafx.h"
#include "image_patch.h"
#include "../../../safememory.h"
#include "../../../process.h"

#include <cstring>

namespace dynamic {

bool write_image_bytes(void* addr, const void* bytes, const std::size_t len) {
	if (!addr || !bytes || len == 0) {
		return false;
	}

	const uintptr_t site = reinterpret_cast<uintptr_t>(addr);
	if (!SafeMemory::is_access_allowed(addr, len, false)) {
		return false;
	}

	ExeImageInfo exe{};
	if (!get_exe_image_info(exe) || site < exe.base || site + len > exe.end) {
		return false;
	}

	DWORD previous = 0;
	if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &previous)) {
		return false;
	}

	std::memcpy(addr, bytes, len);

	DWORD ignored = 0;
	VirtualProtect(addr, len, previous, &ignored);
	FlushInstructionCache(GetCurrentProcess(), addr, len);

	return std::memcmp(addr, bytes, len) == 0;
}

} // namespace dynamic