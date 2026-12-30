#include "../src/climb.hpp"
#include <cmath>
int main()
{
    using skyward::climb_velocity;
    if (!(climb_velocity(100, 0, 0, 0.5f, 0.05) > 0)) return 1;
    if (climb_velocity(100, 0, -5, -0.5f, 0.05) != -5) return 2;
    if (climb_velocity(100, 0, 50, 0.5f, 0.05) != 50) return 3;
    if (std::abs(climb_velocity(100, 0, 0, 0.5f, 10.0) - 0.9f) >= 0.001f) return 4;
    if (climb_velocity(100, 0, 0, 0.5f, -1) != 0) return 5;
    return 0;
}
