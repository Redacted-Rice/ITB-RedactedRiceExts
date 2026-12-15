#ifndef DYNAMIC_COMMON_NULL_RESOURCE_ANCHOR_H
#define DYNAMIC_COMMON_NULL_RESOURCE_ANCHOR_H

#include "../binding_status.h"
#include "../../process.h"

#include <cstdint>

namespace dynamic::common::null_resource_anchor {

// nullResource.png xrefs -> exactly two fns -> classify init vs resource resolver by call graph.
bool discover_init_and_resolver(const ExeImageInfo& exe, std::uintptr_t& initFn, std::uintptr_t& resolverFn,
	DiscoveryError& err);

} // namespace dynamic::common::null_resource_anchor

#endif