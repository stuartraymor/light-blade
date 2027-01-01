// Standalone test: cl /std:c++20 /EHsc /W4 /WX Tests\arrow_state_tests.cpp /Fo:Saved\arrow_state_tests.obj /Fe:Saved\arrow_state_tests.exe
#include "../Source/LightBlade/Core/ArrowState.h"
#include <cstdio>

#define CHECK(X) do { if (!(X)) { std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #X); return 1; } } while (0)

int main()
{
    constexpr int Up = 0, Down = 1, Left = 2, Right = 3;
    dblade::ArrowState keys{};
    for (int i = 0; i < 4; ++i)
    {
        CHECK(!keys.Held(i, false));
        CHECK(keys.Held(i, true));
        CHECK(!keys.Held(i, false));
    }

    // Long holds must not depend on keyboard repeat or Unreal catching up.
    keys.Raw(Up, true);
    for (int frame = 0; frame < 3600; ++frame)
        CHECK(keys.Held(Up, false));

    // A diagonal can survive a repeat on one axis and a release on the other.
    keys.Raw(Right, true);
    keys.Raw(Right, true);
    CHECK(keys.Held(Up, true) && keys.Held(Right, false));
    keys.Raw(Up, false);
    for (int frame = 0; frame < 3600; ++frame)
    {
        CHECK(!keys.Held(Up, true)); // Unreal missed the release.
        CHECK(keys.Held(Right, false));
    }
    keys.Raw(Right, false);
    CHECK(!keys.Held(Right, true));
    CHECK(!keys.Held(Right, false));
    CHECK(!keys.Held(Right, true)); // Delayed Unreal repeat after release.

    // Raw ownership is per key. A release can be the first observed event.
    CHECK(keys.Held(Left, true));
    keys.Raw(Left, false);
    CHECK(!keys.Held(Left, true));
    CHECK(keys.Held(Down, true));
    keys.Raw(Down, true);
    keys.Raw(Up, true);
    CHECK(keys.Held(Up, false) && keys.Held(Down, false));
    keys.Raw(Down, false);
    CHECK(!keys.Held(Down, true) && keys.Held(Up, false));

    // Clear must discard both pressed and released overrides.
    keys.Clear();
    for (int i = 0; i < 4; ++i)
    {
        CHECK(!keys.Held(i, false));
        CHECK(keys.Held(i, true));
    }
    keys.Raw(Up, false);
    CHECK(!keys.Held(Up, true));
    std::puts("Arrow state passed: fallback, sustained holds, independent releases, stale input and reset.");
    return 0;
}
