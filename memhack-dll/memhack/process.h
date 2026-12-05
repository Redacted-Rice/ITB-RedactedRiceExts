#ifndef PROCESS_H
#define PROCESS_H

#include "lua.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct ExeImageSection {
	std::string name;
	uint32_t rva = 0;
	uint32_t virtualSize = 0;
	uintptr_t start = 0;
	uintptr_t end = 0;
};

struct ExeImageInfo {
	uintptr_t base = 0;
	size_t size = 0;
	uintptr_t end = 0;
	std::vector<ExeImageSection> sections;
};

bool get_exe_load_base(uintptr_t& out);

bool get_exe_image_info(ExeImageInfo& out);

const ExeImageSection* find_exe_section(const ExeImageInfo& info, const char* name);

// Get the base address of the executable
int get_exe_base(lua_State* L);

// Get list of heap regions
int get_heap_regions(lua_State* L);

// Add process functions to Lua table
void add_process_functions(lua_State* L);

#endif