// The stress test of Divide, Trim, Merge, Crop, Outline and Minus Back. Not part
// of the normal test run: build the litevector_pathfinder_stress target.
//
//   litevector_pathfinder_stress [scenes] [first]
//
// Scene number n is always the same: 2 to 6 shapes, each operation judged at
// sample points (pathfinder_check.hpp).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "boolean_shapes.hpp"
#include "pathfinder_check.hpp"

namespace
{
int run(int argc, char** argv)
{
    const int scenes = argc > 1 ? static_cast<int>(std::strtol(argv[1], nullptr, 10)) : 2000;
    const int first = argc > 2 ? static_cast<int>(std::strtol(argv[2], nullptr, 10)) : 0;
    int failures = 0;
    for (int n = first; n < first + scenes; ++n)
    {
        stress::Random r{std::mt19937(static_cast<unsigned>(n))};
        std::vector<Shape> shapes;
        const int count = r.whole(2, 6);
        for (int i = 0; i < count; ++i)
        {
            const int kind = n % 3; // curves, or sides and corners shared on a grid
            const Path path = kind == 0   ? stress::blob(r)
                              : kind == 1 ? stress::gridRect(r)
                                          : stress::gridEllipse(r);
            shapes.push_back(pathcheck::painted({path}, i + 1));
        }
        for (int op = 0; op <= static_cast<int>(PathfinderOp::MinusBack); ++op)
        {
            const std::string problem = pathcheck::judge(shapes, static_cast<PathfinderOp>(op), 100);
            if (!problem.empty() && ++failures <= 40)
                std::printf("FAIL scene %d operation %d: %s\n", n, op, problem.c_str());
        }
    }
    std::printf("%d scenes, %d failures\n", scenes, failures);
    return failures == 0 ? 0 : 1;
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        return run(argc, argv);
    }
    catch (...)
    {
        std::puts("stopped by an exception");
        return 2;
    }
}
