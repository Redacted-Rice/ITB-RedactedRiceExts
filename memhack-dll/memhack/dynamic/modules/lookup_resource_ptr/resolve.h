#ifndef DYNAMIC_LOOKUP_RESOURCE_PTR_RESOLVE_H
#define DYNAMIC_LOOKUP_RESOURCE_PTR_RESOLVE_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::lookup_resource_ptr {

struct Sites {
	uintptr_t lookupFn = 0;
	uintptr_t initAddr = 0;
	uintptr_t mapContext = 0;
};

class LookupResourcePtr : public dynamic::Binding {
public:
	static LookupResourcePtr& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	const Sites* sites() const;

private:
	LookupResourcePtr() = default;
	Sites sites_{};
	bool bound_ = false;
};

uintptr_t by_path(lua_State* L, const char* path);

} // namespace dynamic::lookup_resource_ptr

#endif
