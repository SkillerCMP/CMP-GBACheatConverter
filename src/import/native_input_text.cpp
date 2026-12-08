#include "import/native_input_internal.hpp"

#include "core/text.hpp"
#include "formats/ezflash.hpp"

#include <string>
#include <string_view>
#include <utility>

namespace gba::native_input::detail {

// Function: import_ezflash
Result import_ezflash(std::string_view, std::string_view text_value) {
    const std::string source_name = "EZ-Flash .cht";
    std::string normalized = text::normalize_newlines_lf(
        text::strip_utf8_bom(text_value));
    // E7 revision 6 also permits standalone CodeName=commands rows, so
    // recognition uses parsed entries rather than a section heading.
    CheatDocument document = ezflash::parse(normalized);
    if (document.entries.empty()) return {};
    Result result;
    result.recognized = true;
    result.success = true;
    result.source_format = SourceFormat::EzFlashCht;
    result.input_format = InputFormat::EzFlash;
    result.source_name = source_name;
    result.text = std::move(normalized);
    if (!result.text.empty() && result.text.back() != '\n') {
        result.text.push_back('\n');
    }
    result.warnings = document.warnings;
    result.document = std::move(document);
    result.has_document = true;
    return result;
}


} // namespace gba::native_input::detail
