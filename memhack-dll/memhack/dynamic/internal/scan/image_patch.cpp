#include "stdafx.h"
#include "image_patch.h"
#include "../../../safememory.h"
#include "../../../process.h"

namespace dynamic {

bool write_image_bytes(void* addr, const void* bytes, const std::size_t len) {
	if (!addr || !bytes || len == 0) {
		return false;
	}

	const uintptr_t site = reinterpret_cast<uintptr_t>(addr);
	ExeImageInfo exe{};
	if (!get_exe_image_info(exe) || site < exe.base || site + len > exe.end) {
		return false;
	}

	return SafeMemory::write_bytes(addr, len, bytes);
}

} // namespace dynamic