// Minimal test harness shared by `tests` (core) and `app_tests` (editor model).
//
//     TAKT_TEST(formatter_golden_files) { check(..., "message"); }
//
// Tests register themselves; `run_registered_tests` runs all of them, or only those whose name
// contains one of the command-line arguments (`./tests golden fuzz`).
//
// Data files live in tests/data, found by walking up from the test binary and the working
// directory (override with the TAKT_SOURCE_DIR environment variable). Set TAKT_UPDATE_GOLDEN=1 to rewrite
// golden files from the current output instead of comparing against them.
#pragma once

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace takt::test
{

struct TestCase
{
    const char* name;
    void (*fn)();
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

inline bool register_test(const char* name, void (*fn)())
{
    registry().push_back({name, fn});
    return true;
}

inline int& failure_count()
{
    static int failures = 0;
    return failures;
}

inline const char*& current_test()
{
    static const char* name = "";
    return name;
}

inline void check(bool cond, const std::string& msg)
{
    if (!cond)
    {
        std::fprintf(stderr, "FAIL [%s]: %s\n", current_test(), msg.c_str());
        ++failure_count();
    }
}

inline std::filesystem::path& executable_path()
{
    static std::filesystem::path path;
    return path;
}

inline std::filesystem::path source_dir()
{
    if (const char* env = std::getenv("TAKT_SOURCE_DIR"); env && *env)
    {
        return env;
    }
    std::error_code ec;
    for (std::filesystem::path start :
         {std::filesystem::absolute(executable_path(), ec).parent_path(), std::filesystem::current_path(ec)})
    {
        for (auto dir = start; !dir.empty(); dir = dir.parent_path())
        {
            if (std::filesystem::is_directory(dir / "tests" / "data", ec))
            {
                return dir;
            }
            if (dir == dir.parent_path())
            {
                break;
            }
        }
    }
    return std::filesystem::current_path(ec);
}

// Iteration count for randomized tests: `release_count` in optimized builds, a fifth of it in
// debug builds, multiplied by the TAKT_TEST_SCALE environment variable (e.g. 10 for a soak run).
inline int iterations(int release_count)
{
#ifdef NDEBUG
    double n = release_count;
#else
    double n = release_count / 5.0;
#endif
    if (const char* env = std::getenv("TAKT_TEST_SCALE"); env && *env)
    {
        n *= std::atof(env);
    }
    return std::max(1, static_cast<int>(n));
}

// The first line where two texts differ, formatted for a failure message.
inline std::string first_difference(const std::string& expected, const std::string& actual)
{
    size_t line_start = 0;
    for (size_t i = 0; i < std::min(expected.size(), actual.size()); ++i)
    {
        if (expected[i] != actual[i])
        {
            const auto line_of = [&](const std::string& s)
            {
                return s.substr(line_start, s.find('\n', line_start) - line_start);
            };
            return "\n  expected: " + line_of(expected) + "\n  actual:   " + line_of(actual);
        }
        if (expected[i] == '\n')
        {
            line_start = i + 1;
        }
    }
    return expected.size() == actual.size() ? "" : "\n  (one text is a prefix of the other)";
}

inline std::filesystem::path data_dir()
{
    return source_dir() / "tests" / "data";
}

inline bool update_golden()
{
    const char* env = std::getenv("TAKT_UPDATE_GOLDEN");
    return env && std::string_view(env) == "1";
}

inline std::string read_file(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

inline void write_file(const std::filesystem::path& path, const std::string& text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

// Files in `dir` with the given extension, sorted by name (empty if `dir` is missing).
inline std::vector<std::filesystem::path> files_with_extension(const std::filesystem::path& dir,
                                                               std::string_view extension)
{
    std::vector<std::filesystem::path> out;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
    {
        if (entry.is_regular_file() && entry.path().string().ends_with(extension))
        {
            out.push_back(entry.path());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Compares `actual` with the golden file (or rewrites it in update mode). On a mismatch the actual
// output is written next to the test binary's working directory for diffing.
template <typename Equal>
void check_golden(const std::filesystem::path& golden, const std::string& actual, Equal&& equal)
{
    if (update_golden())
    {
        write_file(golden, actual);
        return;
    }
    if (!std::filesystem::exists(golden))
    {
        check(false, "missing golden file " + golden.string() + " (run with TAKT_UPDATE_GOLDEN=1)");
        return;
    }
    if (!equal(read_file(golden), actual))
    {
        const auto actual_path = std::filesystem::temp_directory_path() / ("takt_actual_" + golden.filename().string());
        write_file(actual_path, actual);
        check(false, "output differs from " + golden.string() + "; actual output: " + actual_path.string());
    }
}

inline void check_golden(const std::filesystem::path& golden, const std::string& actual)
{
    check_golden(golden, actual,
                 [](const std::string& a, const std::string& b)
                 {
                     return a == b;
                 });
}

inline int run_registered_tests(int argc, char** argv, const char* suite)
{
    if (argc > 0)
    {
        executable_path() = argv[0];
    }
    auto selected = [&](const char* name)
    {
        if (argc <= 1)
        {
            return true;
        }
        return std::any_of(argv + 1, argv + argc,
                           [&](const char* filter)
                           {
                               return std::string_view(name).find(filter) != std::string_view::npos;
                           });
    };
    auto tests = registry();
    std::sort(tests.begin(), tests.end(),
              [](const TestCase& a, const TestCase& b)
              {
                  return std::string_view(a.name) < b.name;
              });
    int ran = 0;
    for (const auto& t : tests)
    {
        if (selected(t.name))
        {
            current_test() = t.name;
            t.fn();
            ++ran;
        }
    }
    if (failure_count() == 0)
    {
        std::printf("All %s passed (%d test%s).\n", suite, ran, ran == 1 ? "" : "s");
        return 0;
    }
    std::fprintf(stderr, "%d check(s) failed in %s.\n", failure_count(), suite);
    return 1;
}

} // namespace takt::test

#define TAKT_TEST(name)                                                                                                \
    static void name();                                                                                                \
    [[maybe_unused]] static const bool name##_registered = ::takt::test::register_test(#name, name);                   \
    static void name()
