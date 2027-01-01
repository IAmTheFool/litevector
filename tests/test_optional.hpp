#pragma once
#include <optional>
#include <stdexcept>

// The value of an optional a test expects to be filled. An empty one fails the
// test case. clang-tidy sees this check; it does not see one made by REQUIRE.
template <class T>
T valueOf(const std::optional<T>& value)
{
    if (!value)
        throw std::logic_error("expected a value, got an empty optional");
    return *value;
}
