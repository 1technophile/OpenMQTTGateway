#pragma once
#include <cstdio>

namespace TheengsUtils {
inline void _rawToHex(const unsigned char* bytes, char* out, int length) {
  for (int i = 0; i < length; ++i) std::snprintf(out + i * 2, 4, "%02X\r", bytes[i]);
}
} // namespace TheengsUtils
