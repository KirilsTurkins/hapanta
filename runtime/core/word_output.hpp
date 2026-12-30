#pragma once

#include "core/value.hpp"

namespace hap::rt {
// A newly obtained buffer may still contain previous output. Callers must
// either fill every element or discard the value on failure.
V word_output(Kind kind, Shape shape);
void* writable_words(V& value);
} // namespace hap::rt
