#ifndef DYNAMIC_COMMON_STRING_CTOR_H
#define DYNAMIC_COMMON_STRING_CTOR_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::common::string_ctor {

// Backward scan in .text from init / wrapper entry for ctor and resolver calls
constexpr std::uint32_t kInitTextScanBytes = 0x600u;

class StringCtor : public dynamic::Binding {
public:
	static StringCtor& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	std::uintptr_t fn() const;

private:
	StringCtor() = default;
	std::uintptr_t ctorFn_ = 0;
	bool bound_ = false;
};

// Build std::string in the callee's outbound stack slot (sub esp, 0x18), then thiscall.
void* call_thiscall_string_18(std::uintptr_t fn, void* self, std::uintptr_t ctorFn, const char* text);
std::uint8_t call_thiscall_int_string_1c(std::uintptr_t fn, void* self, std::uintptr_t ctorFn, const char* text);

} // namespace dynamic::common::string_ctor

#endif

