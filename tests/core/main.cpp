// Takt core test runner: `tests [name filters...]`, see test_support.hpp.
#include "test_support.hpp"

int main(int argc, char** argv)
{
    return takt::test::run_registered_tests(argc, argv, "Takt core tests");
}
