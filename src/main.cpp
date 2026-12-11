#include <cstdio>
#include <exception>
#include "app/app.hpp"

int main(int argc, char** argv)
{
    // A failure to start (no display, no GPU context) ends with a message and
    // an exit code, not with std::terminate and a core dump.
    try
    {
        App app(argc > 1 ? argv[1] : "");
        return app.run();
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "litevector: %s\n", e.what());
    }
    catch (...)
    {
        std::fprintf(stderr, "litevector: unknown error\n");
    }
    return 1;
}
