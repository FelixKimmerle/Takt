// Editor model test runner: `app_tests [name filters...]`, see tests/common/test_support.hpp.
#include "test_support.hpp"

int main(int argc, char** argv)
{
    return takt::test::run_registered_tests(argc, argv, "Takt editor tests");
}
