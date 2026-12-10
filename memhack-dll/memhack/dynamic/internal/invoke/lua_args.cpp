#include "stdafx.h"
#include "lua_args.h"

#include <cstring>
#include <string>

namespace dynamic::lua_args {

bool checked_name(lua_State* L, const int index, const char** out, std::string& err) {
	const char* text = luaL_checkstring(L, index);
	const std::size_t len = std::strlen(text);
	if (len == 0 || len > 120) {
		err = "name must be 1..120 characters";
		return false;
	}
	for (std::size_t i = 0; i < len; ++i) {
		const auto c = static_cast<unsigned char>(text[i]);
		if (c < 0x20 || c > 0x7E) {
			err = "name must be printable ASCII";
			return false;
		}
	}
	*out = text;
	return true;
}

} // namespace dynamic::lua_args