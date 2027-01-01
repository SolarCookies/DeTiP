#pragma once

// hash, native: what the native hash functions call from other modules. The guest CRT's tolower, which reads no locale
// unlike the host's, now has its native version in lib/crt.

#include "lib/crt/crt.h"  // libcmt::tolower
