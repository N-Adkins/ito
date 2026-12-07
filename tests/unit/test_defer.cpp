#include "common/defer.hpp"
#include "common/types.hpp"

#include <doctest/doctest.h>

using namespace ito;

TEST_CASE("defer runs at scope exit in LIFO order")
{
    i32 order[3] = {0, 0, 0};
    i32 idx = 0;

    {
        defer { order[idx++] = 1; };
        defer { order[idx++] = 2; };
        defer { order[idx++] = 3; };
        CHECK(idx == 0);
    }

    CHECK(idx == 3);
    CHECK(order[0] == 3);
    CHECK(order[1] == 2);
    CHECK(order[2] == 1);
}

TEST_CASE("defer runs on early return and nested scopes")
{
    i32 count = 0;

    auto early_return = [&]() {
        defer { count += 10; };
        {
            defer { count += 1; };
        }
        CHECK(count == 1);
        return;
    };

    early_return();
    CHECK(count == 11);
}
