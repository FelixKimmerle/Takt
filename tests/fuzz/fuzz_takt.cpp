// libFuzzer target for everything that reads .takt text: the parser, the analyzer behind the LSP
// and the editor, completion, the formatter, the source updater and the layout engine.
//
//     CXX=clang++ ./nobcpp --fuzz --no-gui
//     mkdir -p /tmp/takt-corpus
//     UBSAN_OPTIONS=halt_on_error=1 ./build/debug-fuzz/fuzz_takt -dict=tests/fuzz/takt.dict -max_len=4096 \
//         -max_total_time=600 -jobs=4 -workers=4 /tmp/takt-corpus tests/fuzz/corpus
//
// New inputs go into the first directory; tests/fuzz/corpus is the checked-in seed set. Besides crashes
// and sanitizer reports it checks the text contracts the editor relies on (tests/common/text_contracts.hpp).
// Turn each finding into a small file in tests/data/roundtrip or tests/data/parse_errors, and
// replay a crash file with ./build/debug-fuzz/fuzz_takt crash-<hash>.

#include "font.hpp"
#include "layout.hpp"
#include "takt_format.hpp"
#include "takt_lang.hpp"
#include "text_contracts.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

namespace
{

const takt::FontBundle& fonts()
{
    static const takt::FontBundle bundle = []
    {
        takt::FontBundle f;
        f.load_default();
        return f;
    }();
    return bundle;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string text(reinterpret_cast<const char*>(data), size);

    (void)takt::complete_takt(text, static_cast<int>(size % 7), static_cast<int>(size % 13));
    if (const std::string violation = takt::test::check_text_contracts(text); !violation.empty())
    {
        std::fprintf(stderr, "contract violated: %s\n--- input ---\n%s\n--- end ---\n", violation.c_str(),
                     text.c_str());
        std::abort();
    }

    const takt::ParseResult parsed = takt::parse_takt(text);
    if (parsed.ok && parsed.score.measure_count() <= 64) // keep each run fast
    {
        (void)takt::layout_score(parsed.score, fonts());
    }
    return 0;
}
