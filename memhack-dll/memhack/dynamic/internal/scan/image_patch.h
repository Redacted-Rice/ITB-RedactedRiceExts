#ifndef DYNAMIC_IMAGE_PATCH_H
#define DYNAMIC_IMAGE_PATCH_H

#include <cstddef>

namespace dynamic {

// Writes data to bytes in the games code to modify its behavior
bool write_image_bytes(void* addr, const void* bytes, std::size_t len);

} // namespace dynamic

#endif