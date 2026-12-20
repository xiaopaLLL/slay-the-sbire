#pragma once

#include <stdexcept>
#include <string>

namespace coop_test {
inline void check(bool ok, const std::string& msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
void testRules();
}  // namespace coop_test
