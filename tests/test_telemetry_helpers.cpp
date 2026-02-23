// Tests for TelemetryEngine static helper methods.
// These are pure/utility functions that don't require a running engine instance.

#include <gtest/gtest.h>
#include "TelemetryEngine.h"
#include <Windows.h>
#include <vector>
#include <string>
#include <cstring>

using EPS360::TelemetryEngine;

// ── EscapeJson ────────────────────────────────────────────────────────────────

TEST(EscapeJson, EmptyString)
{
    EXPECT_EQ("", TelemetryEngine::EscapeJson(""));
}

TEST(EscapeJson, NoSpecialChars)
{
    EXPECT_EQ("hello world", TelemetryEngine::EscapeJson("hello world"));
}

TEST(EscapeJson, AlphanumericAndPunctuation)
{
    EXPECT_EQ("EPS360 v1.0.0", TelemetryEngine::EscapeJson("EPS360 v1.0.0"));
}

TEST(EscapeJson, DoubleQuote)
{
    EXPECT_EQ("\\\"", TelemetryEngine::EscapeJson("\""));
}

TEST(EscapeJson, Backslash)
{
    EXPECT_EQ("\\\\", TelemetryEngine::EscapeJson("\\"));
}

TEST(EscapeJson, Newline)
{
    EXPECT_EQ("\\n", TelemetryEngine::EscapeJson("\n"));
}

TEST(EscapeJson, CarriageReturn)
{
    EXPECT_EQ("\\r", TelemetryEngine::EscapeJson("\r"));
}

TEST(EscapeJson, Tab)
{
    EXPECT_EQ("\\t", TelemetryEngine::EscapeJson("\t"));
}

TEST(EscapeJson, WindowsPath)
{
    EXPECT_EQ("C:\\\\ProgramData\\\\EPS360",
              TelemetryEngine::EscapeJson("C:\\ProgramData\\EPS360"));
}

TEST(EscapeJson, StringWithQuotedValue)
{
    EXPECT_EQ("say \\\"hello\\\"",
              TelemetryEngine::EscapeJson("say \"hello\""));
}

TEST(EscapeJson, MultilineString)
{
    EXPECT_EQ("line1\\nline2\\nline3",
              TelemetryEngine::EscapeJson("line1\nline2\nline3"));
}

TEST(EscapeJson, AllSpecialCharsInSequence)
{
    // "\t key:\n\"val\\end"  ->  "\\t key:\\n\\\"val\\\\end"
    EXPECT_EQ("\\t key:\\n\\\"val\\\\end",
              TelemetryEngine::EscapeJson("\t key:\n\"val\\end"));
}

// ── ContainsEps360(const char*) ───────────────────────────────────────────────

TEST(ContainsEps360Char, NullPtr)
{
    EXPECT_FALSE(TelemetryEngine::ContainsEps360(static_cast<const char*>(nullptr)));
}

TEST(ContainsEps360Char, EmptyString)
{
    EXPECT_FALSE(TelemetryEngine::ContainsEps360(""));
}

TEST(ContainsEps360Char, ExactUpperCase)
{
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("EPS360"));
}

TEST(ContainsEps360Char, ExactLowerCase)
{
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("eps360"));
}

TEST(ContainsEps360Char, MixedCase)
{
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("Eps360"));
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("ePs360"));
}

TEST(ContainsEps360Char, AsSubstring)
{
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("EPS360Service"));
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("C:\\Program Files\\EPS360\\eps360.exe"));
    EXPECT_TRUE(TelemetryEngine::ContainsEps360("(EPS360)"));
}

TEST(ContainsEps360Char, NoMatch)
{
    EXPECT_FALSE(TelemetryEngine::ContainsEps360("SomeOtherProduct"));
    EXPECT_FALSE(TelemetryEngine::ContainsEps360("EP360"));
    EXPECT_FALSE(TelemetryEngine::ContainsEps360("EPS 360"));
    EXPECT_FALSE(TelemetryEngine::ContainsEps360("Windows"));
}

// ── ContainsEps360(const RecordStrings&) ─────────────────────────────────────

TEST(ContainsEps360Strings, EmptyVector)
{
    TelemetryEngine::RecordStrings strs;
    EXPECT_FALSE(TelemetryEngine::ContainsEps360(strs));
}

TEST(ContainsEps360Strings, SingleMatchingEntry)
{
    TelemetryEngine::RecordStrings strs = { "eps360.exe" };
    EXPECT_TRUE(TelemetryEngine::ContainsEps360(strs));
}

TEST(ContainsEps360Strings, MatchInLaterEntry)
{
    TelemetryEngine::RecordStrings strs = { "Windows", "SomeApp", "EPS360Service" };
    EXPECT_TRUE(TelemetryEngine::ContainsEps360(strs));
}

TEST(ContainsEps360Strings, FullPathInEntry)
{
    TelemetryEngine::RecordStrings strs = {
        "0x1", "DESKTOP-ABC", "C:\\Program Files\\EPS360\\eps360.exe"
    };
    EXPECT_TRUE(TelemetryEngine::ContainsEps360(strs));
}

TEST(ContainsEps360Strings, NoMatchingEntry)
{
    TelemetryEngine::RecordStrings strs = { "Windows", "svchost.exe", "System" };
    EXPECT_FALSE(TelemetryEngine::ContainsEps360(strs));
}

TEST(ContainsEps360Strings, CaseInsensitiveInVector)
{
    TelemetryEngine::RecordStrings strs = { "eps360" };
    EXPECT_TRUE(TelemetryEngine::ContainsEps360(strs));

    TelemetryEngine::RecordStrings strs2 = { "EPS360" };
    EXPECT_TRUE(TelemetryEngine::ContainsEps360(strs2));
}

// ── IsoTimestamp ──────────────────────────────────────────────────────────────

TEST(IsoTimestamp, LengthIs19)
{
    EXPECT_EQ(19u, TelemetryEngine::IsoTimestamp().size());
}

TEST(IsoTimestamp, ContainsDateTimeSeparator)
{
    std::string ts = TelemetryEngine::IsoTimestamp();
    EXPECT_EQ('T', ts[10]);
}

TEST(IsoTimestamp, DateSeparators)
{
    std::string ts = TelemetryEngine::IsoTimestamp();
    EXPECT_EQ('-', ts[4]);
    EXPECT_EQ('-', ts[7]);
}

TEST(IsoTimestamp, TimeSeparators)
{
    std::string ts = TelemetryEngine::IsoTimestamp();
    EXPECT_EQ(':', ts[13]);
    EXPECT_EQ(':', ts[16]);
}

TEST(IsoTimestamp, AllDigitsInRightPlaces)
{
    std::string ts = TelemetryEngine::IsoTimestamp();
    // Positions that must be digits: 0-3, 5-6, 8-9, 11-12, 14-15, 17-18
    for (int i : { 0,1,2,3, 5,6, 8,9, 11,12, 14,15, 17,18 })
        EXPECT_TRUE(isdigit(static_cast<unsigned char>(ts[i])))
            << "Non-digit at position " << i << " in '" << ts << "'";
}

TEST(IsoTimestamp, CalledTwiceReturnsReasonableValues)
{
    // Two timestamps taken close together should be equal or the second >= first
    std::string ts1 = TelemetryEngine::IsoTimestamp();
    std::string ts2 = TelemetryEngine::IsoTimestamp();
    EXPECT_LE(ts1, ts2);
}

// ── RecordTimestamp ───────────────────────────────────────────────────────────

TEST(RecordTimestamp, LengthIs19)
{
    EXPECT_EQ(19u, TelemetryEngine::RecordTimestamp(0).size());
    EXPECT_EQ(19u, TelemetryEngine::RecordTimestamp(1000000).size());
}

TEST(RecordTimestamp, ContainsDateTimeSeparator)
{
    std::string ts = TelemetryEngine::RecordTimestamp(1000000);
    EXPECT_EQ('T', ts[10]);
}

TEST(RecordTimestamp, DateAndTimeSeparators)
{
    std::string ts = TelemetryEngine::RecordTimestamp(1000000);
    EXPECT_EQ('-', ts[4]);
    EXPECT_EQ('-', ts[7]);
    EXPECT_EQ(':', ts[13]);
    EXPECT_EQ(':', ts[16]);
}

TEST(RecordTimestamp, AllDigitsInRightPlaces)
{
    std::string ts = TelemetryEngine::RecordTimestamp(1700000000); // ~Nov 2023
    for (int i : { 0,1,2,3, 5,6, 8,9, 11,12, 14,15, 17,18 })
        EXPECT_TRUE(isdigit(static_cast<unsigned char>(ts[i])))
            << "Non-digit at position " << i << " in '" << ts << "'";
}

TEST(RecordTimestamp, LargerTimestampIsLexicographicallyLater)
{
    // A timestamp from 2020 (1577836800) should sort before one from 2023 (1700000000)
    std::string ts1 = TelemetryEngine::RecordTimestamp(1577836800);
    std::string ts2 = TelemetryEngine::RecordTimestamp(1700000000);
    EXPECT_LT(ts1, ts2);
}

// ── GetStrings ────────────────────────────────────────────────────────────────

// Helper: build a minimal EVENTLOGRECORD buffer with N wide-string entries
// at StringOffset = sizeof(EVENTLOGRECORD).
static std::vector<BYTE> MakeRecordBuffer(const std::vector<std::wstring>& strs)
{
    // Compute total size of all strings
    size_t strBytes = 0;
    for (const auto& s : strs)
        strBytes += (s.size() + 1) * sizeof(wchar_t);

    DWORD total = static_cast<DWORD>(sizeof(EVENTLOGRECORD) + strBytes);
    std::vector<BYTE> buf(total, 0);

    auto* rec          = reinterpret_cast<EVENTLOGRECORD*>(buf.data());
    rec->Length        = total;
    rec->NumStrings    = static_cast<WORD>(strs.size());
    rec->StringOffset  = sizeof(EVENTLOGRECORD);

    wchar_t* p = reinterpret_cast<wchar_t*>(buf.data() + sizeof(EVENTLOGRECORD));
    for (const auto& s : strs) {
        std::memcpy(p, s.c_str(), (s.size() + 1) * sizeof(wchar_t));
        p += s.size() + 1;
    }
    return buf;
}

TEST(GetStrings, EmptyWhenNumStringsIsZero)
{
    auto buf = MakeRecordBuffer({});
    auto strs = TelemetryEngine::GetStrings(
        reinterpret_cast<EVENTLOGRECORD*>(buf.data()));
    EXPECT_TRUE(strs.empty());
}

TEST(GetStrings, SingleAsciiString)
{
    auto buf = MakeRecordBuffer({ L"eps360.exe" });
    auto strs = TelemetryEngine::GetStrings(
        reinterpret_cast<EVENTLOGRECORD*>(buf.data()));
    ASSERT_EQ(1u, strs.size());
    EXPECT_EQ("eps360.exe", strs[0]);
}

TEST(GetStrings, MultipleStrings)
{
    auto buf = MakeRecordBuffer({ L"EPS360", L"SomethingElse", L"C:\\path\\file.exe" });
    auto strs = TelemetryEngine::GetStrings(
        reinterpret_cast<EVENTLOGRECORD*>(buf.data()));
    ASSERT_EQ(3u, strs.size());
    EXPECT_EQ("EPS360",            strs[0]);
    EXPECT_EQ("SomethingElse",     strs[1]);
    EXPECT_EQ("C:\\path\\file.exe", strs[2]);
}

TEST(GetStrings, NonAsciiCharsBecomeQuestionMarks)
{
    // Inject a wide char outside ASCII (U+00E9 = é)
    std::wstring s = L"caf\u00E9";  // "café"
    auto buf = MakeRecordBuffer({ s });
    auto strs = TelemetryEngine::GetStrings(
        reinterpret_cast<EVENTLOGRECORD*>(buf.data()));
    ASSERT_EQ(1u, strs.size());
    EXPECT_EQ("caf?", strs[0]);
}

TEST(GetStrings, EmptyStringsPreserved)
{
    auto buf = MakeRecordBuffer({ L"first", L"", L"third" });
    auto strs = TelemetryEngine::GetStrings(
        reinterpret_cast<EVENTLOGRECORD*>(buf.data()));
    ASSERT_EQ(3u, strs.size());
    EXPECT_EQ("first", strs[0]);
    EXPECT_EQ("",      strs[1]);
    EXPECT_EQ("third", strs[2]);
}
