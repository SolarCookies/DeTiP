#pragma once

// symboltable, native: what the native symbol table library calls from other modules. The guest CRT's bsearch, whose
// halving decides which of several equal hash entries GetSymbolByName lands on, now has its native version in lib/crt.

#include "lib/crt/crt.h"  // libcmt::bsearch
