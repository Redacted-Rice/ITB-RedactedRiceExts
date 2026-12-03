#include "stdafx.h"
#include "process.h"
#include "safememory.h"

#include <cstring>

namespace {

bool fill_module_bounds(ExeImageInfo& out) {
	HMODULE module = GetModuleHandle(nullptr);
	if (!module) {
		return false;
	}

	MODULEINFO moduleInfo{};
	if (!GetModuleInformation(GetCurrentProcess(), module, &moduleInfo, sizeof(moduleInfo))) {
		out.base = reinterpret_cast<uintptr_t>(module);
		return out.base != 0;
	}

	out.base = reinterpret_cast<uintptr_t>(moduleInfo.lpBaseOfDll);
	out.size = static_cast<size_t>(moduleInfo.SizeOfImage);
	out.end = out.base + out.size;
	return true;
}

bool parse_exe_sections(ExeImageInfo& out) {
	auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(out.base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
		return false;
	}

	auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(out.base + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE) {
		return false;
	}

	out.sections.clear();
	auto section = IMAGE_FIRST_SECTION(nt);
	for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
		ExeImageSection sec{};
		char name[9]{};
		memcpy(name, section->Name, 8);
		sec.name = name;
		sec.rva = section->VirtualAddress;
		sec.virtualSize = section->Misc.VirtualSize;
		sec.start = out.base + section->VirtualAddress;
		sec.end = sec.start + sec.virtualSize;
		out.sections.push_back(std::move(sec));
	}

	return true;
}

} // namespace

bool get_exe_load_base(uintptr_t& out) {
	ExeImageInfo info{};
	if (!fill_module_bounds(info)) {
		return false;
	}
	out = info.base;
	return out != 0;
}

bool get_exe_image_info(ExeImageInfo& out) {
	if (!fill_module_bounds(out)) {
		return false;
	}
	return parse_exe_sections(out);
}

const ExeImageSection* find_exe_section(const ExeImageInfo& info, const char* name) {
	for (const auto& sec : info.sections) {
		if (_stricmp(sec.name.c_str(), name) == 0) {
			return &sec;
		}
	}
	return nullptr;
}

int get_exe_base(lua_State* L) {
	uintptr_t base = 0;
	if (!get_exe_load_base(base)) {
		HMODULE exeBase = GetModuleHandle(nullptr);
		base = reinterpret_cast<uintptr_t>(exeBase);
	}
	lua_pushinteger(L, static_cast<lua_Integer>(base));
	return 1;
}

int get_heap_regions(lua_State* L) {
	bool write = lua_toboolean(L, 1);

	// Get the cached process heap regions from the validator
	const std::vector<SafeMemory::Region>& regions = SafeMemory::get_heap_regions(write);

	// Create a table to hold heap information
	lua_newtable(L);

	int regionIndex = 1;
	for (const auto& region : regions) {
		// Add this region to the table
		lua_pushinteger(L, regionIndex);
		lua_newtable(L);

		// base address
		lua_pushstring(L, "base");
		lua_pushinteger(L, (lua_Integer)region.base);
		lua_rawset(L, -3);

		// size
		lua_pushstring(L, "size");
		lua_pushinteger(L, (lua_Integer)region.size);
		lua_rawset(L, -3);

		// end address
		lua_pushstring(L, "end");
		lua_pushinteger(L, (lua_Integer)((char*)region.base + region.size));
		lua_rawset(L, -3);

		// Add to parent table
		lua_rawset(L, -3);
		regionIndex++;
	}

	return 1;
}

void add_process_functions(lua_State* L) {
	if (!lua_istable(L, -1)) {
		luaL_error(L, "add_process_functions failed: parent table does not exist");
	}

	lua_pushstring(L, "getExeBase");
	lua_pushcfunction(L, get_exe_base);
	lua_rawset(L, -3);

	lua_pushstring(L, "getHeapRegions");
	lua_pushcfunction(L, get_heap_regions);
	lua_rawset(L, -3);
}