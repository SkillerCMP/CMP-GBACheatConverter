#include "test_support.hpp"

namespace gba::tests {

void test_encrypted_stream_to_ez() {
    const std::string raw =
        "Encrypted EZ:\n72024C10 9EB7\n32024C10 00C2\n";
    const gba::codebreaker::Seed seed{0x9ABCDEF0U, 0x1234U};
    const auto document = gba::codebreaker::parse(
        gba::codebreaker::format_raw(raw, false, seed), {true});
    const auto output = gba::ezflash::export_document(document);
    require(output.success && output.text.find(
                "=IF:W16,24C10,9EB7;W8:24C10,C2;ENDIF;") !=
                std::string::npos,
            "Encrypted CodeBreaker input did not convert to Enhanced v4");
}

void test_gameshark_condition_to_ez() {
    const auto document = gba::gameshark::parse(
        "GSA Conditional:\nD2024C10 00009EB7\n02024C10 000000C2\n",
        {false});
    const auto output = gba::ezflash::export_document(document);
    require(output.success && output.text.find(
                "=IF:W16,24C10,9EB7;W8:24C10,C2;ENDIF;") !=
                std::string::npos,
            "GameShark condition did not convert to width-aware EZ syntax");
}

void test_armax_write_to_ez() {
    const auto document = gba::armax::parse(
        "AR MAX Money:\n04225BC4 000F423F\n", {false});
    const auto output = gba::ezflash::export_document(document);
    require(output.success && output.text.find(
                "=W32:25BC4,000F423F;") != std::string::npos,
            "AR MAX 32-bit write did not become one W32 record");
}

void test_armax_next_two_condition_to_ez() {
    const auto document = gba::armax::parse(
        "AR MAX Conditional:\n"
        "4A224C10 00009EB7\n"
        "00224C10 000000C2\n"
        "00224C11 000000D3\n", {false});
    const auto output = gba::ezflash::export_document(document);
    require(output.success && output.text.find(
                "=IF:W16,24C10,9EB7;W8:24C10,C2;W8:24C11,D3;ENDIF;") !=
                std::string::npos,
            "AR MAX next-two condition did not convert to one condition block");
}

void test_xploder_raw_to_ez() {
    const auto document = gba::xploder::parse(
        "Xploder Conditional:\n72024C10 9EB7\n32024C10 00C2\n",
        {false});
    const auto output = gba::ezflash::export_document(document);
    require(output.success && output.text.find(
                "=IF:W16,24C10,9EB7;W8:24C10,C2;ENDIF;") !=
                std::string::npos,
            "Xploder condition did not convert to Enhanced v4");
}

void test_ezflash_original_on_only() {
    const auto document = gba::codebreaker::parse(
        "Original Mode:\n82025BC4 423F\n72024C10 9EB7\n32024C10 00C2\n",
        {false});
    gba::ezflash::Options options;
    options.mode = gba::ezflash::Mode::Original;
    const auto output = gba::ezflash::export_document(document, options);
    require(output.text.find("ON=25BC4,3F,42;") != std::string::npos &&
            output.text.find("24C10,C2") == std::string::npos &&
            !output.success,
            "Stock Original mode did not remain byte-list only");
}

void test_ezflash_parse_original_to_codebreaker() {
    const auto document = gba::ezflash::parse(
        "[Infinite Money]\nON=25BC4,3F,42,0F,00;\n");
    const auto output = gba::codebreaker::export_document(document, {});
    require(output.success && output.text.find("82025BC4 423F") !=
                std::string::npos &&
            output.text.find("82025BC6 000F") != std::string::npos,
            "Stock Original byte-list input did not convert to CodeBreaker");
}

void test_ezflash_parse_cheat_mod_roundtrip() {
    const std::string input =
        "[Sapphire]\n"
        "Balloon=IF:W16,80130,00BF;W16:405B0,0000;W16:405B8,0200;"
        "ENDIF;IF:W16,405C0,EA3F;W16:405C0,EA4A;ENDIF;\n";
    const auto document = gba::ezflash::parse(input);
    const auto output = gba::ezflash::export_document(document);
    require(document.warnings.empty() && output.success &&
            output.text.find("Balloon=IF:W16,80130,00BF;") !=
                std::string::npos,
            "Enhanced grouped input did not round-trip");
}

void test_ezflash_grouped_condition_to_fcd_repeats_condition() {
    const auto document = gba::ezflash::parse(
        "[Wide Conditional]\n"
        "ON=IF:W16,202,0001;W16:43AFA,007D;W16:43AFC,000B;ENDIF;\n");
    const auto output = gba::codebreaker::export_document(document, {});
    require(output.success && output.text.find(
                "72000202 0001\n53003AFA 0002\n7D000B00 0000") != std::string::npos,
            "Grouped condition did not preserve both FCD writes");
}

void test_ezflash_compound_condition_does_not_leak() {
    const auto document = gba::ezflash::parse(
        "[Compound]\n"
        "ON=IF:W16,202,0001;IF:W16,204,0002;W16:300,1234;"
        "ENDIF;ENDIF;\n");
    const auto armax = gba::armax::export_document(document, {false});
    require(armax.success &&
            armax.text.find("4A200202 00000001") != std::string::npos &&
            armax.text.find("0A200204 00000002") != std::string::npos &&
            armax.text.find("02200300 00001234") != std::string::npos,
            "Nested conditions did not remain dependent in AR MAX output");
}

void test_ezflash_original_syntax_detection() {
    require(gba::ezflash::detect_syntax(
                "[Original]\nON=2100,11,22;\n") ==
                gba::ezflash::Syntax::Original,
            "Original EZ-Flash syntax was not detected");
    require(gba::ezflash::detect_syntax(
                "Enhanced=W16:2100,2211;\n") ==
                gba::ezflash::Syntax::Enhanced,
            "Enhanced EZ-Flash syntax was not detected");
    require(gba::ezflash::detect_syntax(
                "[Original]\nON=2100,11;\nEnhanced=W8:2200,22;\n") ==
                gba::ezflash::Syntax::Mixed,
            "Mixed EZ-Flash syntax was not detected");
}

void test_ezflash_original_to_enhanced_condenses_safely() {
    const std::string input =
        "[Fill Test]\n"
        "ON=2100,AA,AA,AA,AA,AA,AA,AA,AA,AA,AA,AA,AA;\n"
        "[Slide Test]\n"
        "ON=2200,00,01,02,03,04,05,06,07,08,09,0A,0B,0C,0D,0E,0F;\n"
        "[Mixed]\n"
        "ON=2300,11,22,33,44,55,66;\n";
    const auto document = gba::ezflash::parse(input);
    const auto output = gba::ezflash::export_document(document);
    require(output.success && output.warnings.empty(),
            "Original EZ-Flash migration produced warnings");
    require(output.text.find(
                "Fill Test=FILL:W32,2100,00000003,AAAAAAAA;") !=
                std::string::npos,
            "Repeated original bytes were not condensed to FILL");
    require(output.text.find(
                "Slide Test=SLIDE:W32,2200,00000004,00000004,04040404,03020100;") !=
                std::string::npos,
            "Sequential original bytes were not condensed to SLIDE");
    require(output.text.find(
                "Mixed=W32:2300,44332211;W16:2304,6655;") !=
                std::string::npos,
            "General original byte lists were not condensed to W32/W16");
    require(output.text.find("[Fill Test]") == std::string::npos,
            "Stock [Code]/ON= input was incorrectly retained as an E7 group");
}

// Function: test_ezflash_payload_patterns_preserve_wrap_and_fallback
void test_ezflash_payload_patterns_preserve_wrap_and_fallback() {
    constexpr std::uint8_t widths[] = {1U, 2U, 4U};
    for (const std::uint8_t width : widths) {
        const std::uint32_t mask = width == 1U
            ? 0xFFU : (width == 2U ? 0xFFFFU : 0xFFFFFFFFU);
        const std::uint32_t first = mask - 1U;
        for (const bool irregular : {false, true}) {
            Operation write;
            write.kind = OperationKind::Write;
            write.address = 0x02001000U;
            ByteMap expected;
            for (std::uint32_t index = 0U; index < 65U; ++index) {
                std::uint32_t value = (first + index) & mask;
                if (irregular && index == 64U) value ^= 0x80U;
                for (std::uint32_t byte = 0U; byte < width; ++byte) {
                    const auto part = static_cast<std::uint8_t>(
                        (value >> (byte * 8U)) & 0xFFU);
                    write.byte_payload.push_back(part);
                    expected[write.address + index * width + byte] = part;
                }
            }
            CheatDocument document;
            document.entries.push_back(CheatEntry{"Payload Pattern", {write}});
            const auto output = gba::ezflash::export_document(document);
            require(output.success && output.warnings.empty(),
                    "Valid direct payload pattern produced an EZ-Flash warning");
            if (!irregular) {
                const std::string expected_text =
                    std::string("Payload Pattern=SLIDE:") +
                    (width == 1U ? "W8" : (width == 2U ? "W16" : "W32")) +
                    ",1000,00000041," + gba::text::hex(width, 8U) +
                    ",00000001," + gba::text::hex(first, width * 2U) + ";\n";
                require(output.text == expected_text,
                        "Direct payload wrap changed SLIDE width, count, step, or start value");
            } else {
                require(output.text.find("SLIDE:") == std::string::npos &&
                        output.text.find("FILL:") == std::string::npos,
                        "A late irregular payload value was incorrectly condensed to a pattern");
            }

            const auto reparsed = gba::ezflash::parse(output.text);
            require(reparsed.warnings.empty() && reparsed.entries.size() == 1U,
                    "Direct payload pattern output did not reparse cleanly");
            ByteMap actual;
            for (const Operation& operation : reparsed.entries[0].operations) {
                require(operation.kind == OperationKind::Write &&
                        (operation.width == 1U || operation.width == 2U ||
                         operation.width == 4U),
                        "Direct payload output unexpectedly introduced a non-write operation");
                const std::uint32_t step = operation.address_step == 0
                    ? operation.width
                    : static_cast<std::uint32_t>(operation.address_step);
                for (std::uint32_t index = 0U; index < operation.repeat; ++index) {
                    const std::uint32_t value = operation.value + index *
                        static_cast<std::uint32_t>(operation.value_step);
                    for (std::uint32_t byte = 0U; byte < operation.width; ++byte) {
                        actual[operation.address + index * step + byte] =
                            static_cast<std::uint8_t>(
                                (value >> (byte * 8U)) & 0xFFU);
                    }
                }
            }
            require(actual == expected && actual.size() == 65U * width,
                    "Direct payload pattern conversion changed wrapped or fallback write bytes");
        }
    }
}

} // namespace gba::tests
