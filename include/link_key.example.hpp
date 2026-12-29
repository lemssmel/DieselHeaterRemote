#pragma once
#include "link.hpp"

// Copy to link_key.hpp and fill in 16 random bytes, the same for both units:
//   python3 -c "import secrets; print(', '.join(f'0x{b:02X}' for b in secrets.token_bytes(16)))"
// Git ignores link_key.hpp. Never put the key in this file. All zeros means that the key is missing.
constexpr radiolink::Key LinkKey = {{0}};
