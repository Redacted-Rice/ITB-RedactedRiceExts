#include "stdafx.h"
#include "memory.h"
#include "safememory.h"
#include "lua_helpers.h"
#include <cmath>
#include <cstring>

static bool READ_ONLY = false;
static bool READ_WRITE = true;


// Misc memory functions
std::uintptr_t userdata_addr_at(lua_State* L, int index) {
	luaL_checktype(L, index, LUA_TUSERDATA);
	void*** userdata = reinterpret_cast<void***>(lua_touserdata(L, index));
	if (userdata == nullptr) {
		luaL_error(L, "invalid userdata");
	}
	return static_cast<std::uintptr_t>(reinterpret_cast<size_t>(userdata[0][2]));
}

std::uintptr_t userdata_addr_from_global(lua_State* L, const char* globalName) {
	if (!globalName || globalName[0] == '\0') {
		return 0;
	}
	lua_getglobal(L, globalName);
	if (!lua_isuserdata(L, -1)) {
		lua_pop(L, 1);
		return 0;
	}
	void*** userdata = reinterpret_cast<void***>(lua_touserdata(L, -1));
	lua_pop(L, 1);
	if (userdata == nullptr || userdata[0] == nullptr) {
		return 0;
	}
	return static_cast<std::uintptr_t>(reinterpret_cast<size_t>(userdata[0][2]));
}

int get_userdata_addr(lua_State* L) {
	const std::uintptr_t addr = userdata_addr_at(L, 1);
	lua_pushinteger(L, static_cast<lua_Integer>(addr));
	return 1;
}

// Optional second argument: allocation size in bytes including the null terminator
// (must be >= len + 1). When omitted, allocates the minimal multiple of 
// STRING_BUFFER_SEGMENT_SIZE that fits the string.
int alloc_null_term_string(lua_State* L) {
	size_t len;
	const char* src = luaL_checklstring(L, 1, &len);

	size_t allocSize = static_cast<size_t>(
		std::ceil((len + 1.0) / static_cast<double>(STRING_BUFFER_SEGMENT_SIZE))) * STRING_BUFFER_SEGMENT_SIZE;
	if (lua_gettop(L) >= 2 && !lua_isnoneornil(L, 2)) {
		allocSize = (size_t)luaL_checkinteger(L, 2);
	}

	if (allocSize < len + 1) {
		luaL_errorf(L, "alloc_null_term_string failed: alloc size %lu is smaller than string length + null (%lu)",
			(unsigned long)allocSize, (unsigned long)(len + 1));
		return 0;
	}

	if (allocSize > (size_t)MAX_NULL_TERM_STRING_LENGTH) {
		luaL_errorf(L, "alloc_null_term_string failed: alloc size cannot exceed %d (including null terminator), got %lu",
			MAX_NULL_TERM_STRING_LENGTH, (unsigned long)allocSize);
		return 0;
	}

	char* raw = new char[allocSize];
	std::memcpy(raw, src, len);
	// Set remaining bytes (including null term) to 0
	std::memset(raw + len, 0, allocSize - len);

	lua_pushinteger(L, (size_t) raw);
	return 1;
}

int alloc_byte_array(lua_State* L) {
	size_t size = (size_t)luaL_checkinteger(L, 1);
	if (size == 0) {
		luaL_error(L, "alloc_byte_array failed: size must be positive");
		return 0;
	}
	if (size > (size_t)MAX_BYTE_ARRAY_LENGTH) {
		luaL_errorf(L, "alloc_byte_array failed: size cannot exceed %d, got %lu", MAX_BYTE_ARRAY_LENGTH, (unsigned long)size);
		return 0;
	}
	void* raw = operator new[](size);
	std::memset(raw, 0, size);
	lua_pushinteger(L, (lua_Integer)(size_t)raw);
	return 1;
}

int free_byte_array(lua_State* L) {
	void* addr = (void*)(size_t)luaL_checkinteger(L, 1);
	if (addr == nullptr) {
		luaL_error(L, "free_byte_array failed: cannot free NULL");
		return 0;
	}
	operator delete[]((char*)addr);
	return 0;
}

int free_null_term_string(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	
	if (addr == NULL) {
		luaL_error(L, "free_null_term_string failed: cannot free NULL pointer");
		return 0;
	}
	
	// Free the memory allocated with new[]
	// Note: This assumes the memory was allocated with new[]
	// Using delete[] on memory not allocated with new[] will cause undefined behavior
	delete[] (char*)addr;
	
	return 0;
}

// Read functions - return the value at the given address
int read_byte(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(unsigned char), READ_ONLY)) {
		luaL_errorf(L, "read_byte failed: read from address 0x%p not allowed", addr);
		return 0;
	}
	lua_pushinteger(L, *(unsigned char*)addr);
	return 1;
}

int read_int(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(int), READ_ONLY)) {
		luaL_errorf(L, "read_int (or pointer) failed: read from address 0x%p not allowed", addr);
		return 0;
	}
	lua_pushinteger(L, *(int*)addr);
	return 1;
}

int read_bool(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(bool), READ_ONLY)) {
		luaL_errorf(L, "read_bool failed: read from address 0x%p not allowed", addr);
		return 0;
	}
	lua_pushboolean(L, *(bool*)addr);
	return 1;
}

int read_double(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(double), READ_ONLY)) {
		luaL_errorf(L, "read_double failed: read from address 0x%p not allowed", addr);
		return 0;
	}
	lua_pushnumber(L, *(double*)addr);
	return 1;
}

int read_float(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(float), READ_ONLY)) {
		luaL_errorf(L, "read_float failed: read from address 0x%p not allowed", addr);
		return 0;
	}
	lua_pushnumber(L, *(float*)addr);
	return 1;
}

// Reads a null-terminated string from memory
// Handles partial memory access by reading what's available and checking for null terminator
int read_null_term_string(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	int max_length = luaL_checkinteger(L, 2);

	// Validate max_length (including null terminator)
	if (max_length <= 0) {
		luaL_error(L, "read_null_term_string failed: max_length must be positive");
		return 0;
	} else if (max_length > MAX_NULL_TERM_STRING_LENGTH) {
		luaL_errorf(L, "read_null_term_string failed: max_length cannot exceed %d (including null terminator), got %d", MAX_NULL_TERM_STRING_LENGTH, max_length);
		return 0;
	}

	// Get the number of bytes we can actually read up to max length
	size_t accessible_size = SafeMemory::get_accessible_size(addr, max_length, READ_ONLY);
	if (accessible_size == 0) {
		luaL_errorf(L, "read_null_term_string failed: read from address 0x%p not allowed", addr);
		return 0;
	}

	// Use strnlen to find the actual string length
	const char* str_ptr = (const char*)addr;
	size_t str_len = strnlen(str_ptr, accessible_size);

	// If we didn't find a null terminator within accessible memory we failed to read it
	if (str_len == accessible_size && accessible_size < (size_t)max_length) {
		luaL_errorf(L, "read_null_term_string failed: no null terminator found in accessible memory (0x%p, accessible: %lu, requested: %d)",
			addr, (unsigned long)accessible_size, max_length);
		return 0;
	}

	// Return the found string
	lua_pushlstring(L, str_ptr, str_len);
	return 1;
}

int read_pointer(lua_State* L) {
	return read_int(L);
}

int read_byte_array(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	int length = luaL_checkinteger(L, 2);

	if (length < 0) {
		luaL_error(L, "read_byte_array failed: length must be non-negative");
		return 0;
	} else if (length > MAX_BYTE_ARRAY_LENGTH) {
		luaL_errorf(L, "read_byte_array failed: length cannot exceed %d (including null terminator), got %d", MAX_BYTE_ARRAY_LENGTH, length);
		return 0;
	}

	if (!SafeMemory::is_access_allowed(addr, length, READ_ONLY)) {
		luaL_errorf(L, "read_byte_array failed: read from address 0x%p (len %d) not allowed", addr, length);
		return 0;
	}

	// Return as Lua string (can handle non-null terminated binary data)
	const char* bytes = (const char*)addr;
	lua_pushlstring(L, bytes, length);

	return 1;
}


// Write functions - write a value to the given address
int write_byte(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	int value = luaL_checkinteger(L, 2);

	// Ensure the value is good and access is allowed
	if (value < 0 || value > 255) {
		luaL_errorf(L, "write_byte failed: passed value is not in range 0 - 255, got %d", value);
	} else if (!SafeMemory::is_access_allowed(addr, sizeof(unsigned char), READ_WRITE)) {
		luaL_errorf(L, "write_byte failed: write to address 0x%p not allowed", addr);
		return -1;
	}

	*(unsigned char*)addr = (unsigned char)value;
	return 0;
}

int write_int(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(int), READ_WRITE)) {
		luaL_errorf(L, "write_int (or pointer) failed: write to address 0x%p not allowed", addr);
		return -1;
	}
	int value = luaL_checkinteger(L, 2);
	*(int*)addr = value;
	return 0;
}

int write_bool(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(bool), READ_WRITE)) {
		luaL_errorf(L, "write_bool failed: write to address 0x%p not allowed", addr);
		return -1;
	}
	bool value = lua_toboolean(L, 2);
	*(bool*)addr = value;
	return 0;
}

int write_double(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	if (!SafeMemory::is_access_allowed(addr, sizeof(double), READ_WRITE)) {
		luaL_errorf(L, "write_double failed: write to address 0x%p not allowed", addr);
		return -1;
	}
	double value = luaL_checknumber(L, 2);
	*(double*)addr = value;
	return 0;
}

int write_float(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	float value = (float)luaL_checknumber(L, 2);
	if (!SafeMemory::is_access_allowed(addr, sizeof(float), READ_WRITE)) {
		luaL_errorf(L, "write_float failed: write to address 0x%p not allowed", addr);
		return -1;
	}
	*(float*)addr = value;
	return 0;
}

int write_null_term_string(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	const char* value = luaL_checkstring(L, 2);
	int max_length = luaL_checkinteger(L, 3);

	// Validate max_length (including null terminator)
	if (max_length <= 0) {
		luaL_error(L, "write_null_term_string failed: max_length must be positive");
		return -1;
	} else if (max_length > MAX_NULL_TERM_STRING_LENGTH) {
		luaL_errorf(L, "write_null_term_string failed: max_length cannot exceed %d (including null terminator), got %d", MAX_NULL_TERM_STRING_LENGTH, max_length);
		return -1;
	}

	// Get the actual length of the string (including null terminator) and ensure it's within the allowed value
	size_t length = strlen(value) + 1;
	if (length > (size_t)max_length) {
		luaL_errorf(L, "write_null_term_string failed: string length %lu exceeds max_length %d", (unsigned long)length, max_length);
		return -1;
	}

	// Validate memory access
	if (!SafeMemory::is_access_allowed(addr, length, READ_WRITE)) {
		luaL_errorf(L, "write_null_term_string failed: write to address 0x%p (len %lu) not allowed", addr, (unsigned long)length);
		return -1;
	}

	// Copy the data over
	unsigned char* bytes = (unsigned char*)addr;
	memcpy(bytes, value, length);

	return 0;
}

int write_pointer(lua_State* L) {
	return write_int(L);
}

int write_byte_array(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);

	// Accept string for byte array
	if (!lua_isstring(L, 2)) {
		luaL_error(L, "write_byte_array failed: expected string for byte array data");
		return -1;
	}

	size_t length;
	const char* data = lua_tolstring(L, 2, &length);

	if (length < 0) {
		luaL_error(L, "write_byte_array failed: length must be non-negative");
		return -1;
	} else if (length > MAX_BYTE_ARRAY_LENGTH) {
		luaL_errorf(L, "write_byte_array failed: length cannot exceed %d (including null terminator), got %d", MAX_BYTE_ARRAY_LENGTH, length);
		return 0;
	}

	if (!SafeMemory::is_access_allowed(addr, (int)length, READ_WRITE)) {
		luaL_errorf(L, "write_byte_array failed: write to address 0x%p (len %lu) not allowed", addr, (unsigned long)length);
		return -1;
	}

	// Copy the string data to memory
	memcpy(addr, data, length);

	return 0;
}

// Expose SafeMemory functions
int safe_is_access_allowed(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	int size = luaL_checkinteger(L, 2);
	bool write = lua_toboolean(L, 3);  // Optional, defaults to false (read-only)

	if (size <= 0) {
		lua_pushboolean(L, false);
		return 1;
	}

	bool allowed = SafeMemory::is_access_allowed(addr, size, write);
	lua_pushboolean(L, allowed);
	return 1;
}

int safe_get_accessible_size(lua_State* L) {
	void* addr = (void*)luaL_checkinteger(L, 1);
	int requested_size = luaL_checkinteger(L, 2);
	bool write = lua_toboolean(L, 3);  // Optional, defaults to false (read-only)

	if (requested_size <= 0) {
		lua_pushinteger(L, 0);
		return 1;
	}

	size_t accessible = SafeMemory::get_accessible_size(addr, requested_size, write);
	lua_pushinteger(L, (int)accessible);
	return 1;
}

// Register all memory functions with Lua
void add_memory_functions(lua_State* L) {
	if (!lua_istable(L, -1)) {
		luaL_error(L, "add_memory_functions failed: parent table does not exist");
	}

	lua_pushstring(L, "MAX_NULL_TERM_STRING_LENGTH");
	lua_pushinteger(L, MAX_NULL_TERM_STRING_LENGTH);
	lua_rawset(L, -3);

	lua_pushstring(L, "STRING_BUFFER_SEGMENT_SIZE");
	lua_pushinteger(L, (lua_Integer)STRING_BUFFER_SEGMENT_SIZE);
	lua_rawset(L, -3);

	lua_pushstring(L, "MAX_BYTE_ARRAY_LENGTH");
	lua_pushinteger(L, MAX_BYTE_ARRAY_LENGTH);
	lua_rawset(L, -3);

	lua_pushstring(L, "getUserdataAddr");
	lua_pushcfunction(L, get_userdata_addr);
	lua_rawset(L, -3);

	lua_pushstring(L, "allocNullTermString");
	lua_pushcfunction(L, alloc_null_term_string);
	lua_rawset(L, -3);

	lua_pushstring(L, "freeNullTermString");
	lua_pushcfunction(L, free_null_term_string);
	lua_rawset(L, -3);

	lua_pushstring(L, "allocByteArray");
	lua_pushcfunction(L, alloc_byte_array);
	lua_rawset(L, -3);

	lua_pushstring(L, "freeByteArray");
	lua_pushcfunction(L, free_byte_array);
	lua_rawset(L, -3);

	// Read functions
	lua_pushstring(L, "readInt");
	lua_pushcfunction(L, read_int);
	lua_rawset(L, -3);

	lua_pushstring(L, "readBool");
	lua_pushcfunction(L, read_bool);
	lua_rawset(L, -3);

	lua_pushstring(L, "readDouble");
	lua_pushcfunction(L, read_double);
	lua_rawset(L, -3);

	lua_pushstring(L, "readFloat");
	lua_pushcfunction(L, read_float);
	lua_rawset(L, -3);

	lua_pushstring(L, "readByte");
	lua_pushcfunction(L, read_byte);
	lua_rawset(L, -3);

	lua_pushstring(L, "readNullTermString");
	lua_pushcfunction(L, read_null_term_string);
	lua_rawset(L, -3);

	lua_pushstring(L, "readPointer");
	lua_pushcfunction(L, read_pointer);
	lua_rawset(L, -3);

	lua_pushstring(L, "readByteArray");
	lua_pushcfunction(L, read_byte_array);
	lua_rawset(L, -3);

	// Write functions
	lua_pushstring(L, "writeInt");
	lua_pushcfunction(L, write_int);
	lua_rawset(L, -3);

	lua_pushstring(L, "writeBool");
	lua_pushcfunction(L, write_bool);
	lua_rawset(L, -3);

	lua_pushstring(L, "writeDouble");
	lua_pushcfunction(L, write_double);
	lua_rawset(L, -3);

	lua_pushstring(L, "writeFloat");
	lua_pushcfunction(L, write_float);
	lua_rawset(L, -3);

	lua_pushstring(L, "writeByte");
	lua_pushcfunction(L, write_byte);
	lua_rawset(L, -3);

	lua_pushstring(L, "writeNullTermString");
	lua_pushcfunction(L, write_null_term_string);
	lua_rawset(L, -3);

	lua_pushstring(L, "writePointer");
	lua_pushcfunction(L, write_pointer);
	lua_rawset(L, -3);

	lua_pushstring(L, "writeByteArray");
	lua_pushcfunction(L, write_byte_array);
	lua_rawset(L, -3);

	// Safe memory functions
	lua_pushstring(L, "isAccessAllowed");
	lua_pushcfunction(L, safe_is_access_allowed);
	lua_rawset(L, -3);

	lua_pushstring(L, "getAccessibleSize");
	lua_pushcfunction(L, safe_get_accessible_size);
	lua_rawset(L, -3);
}