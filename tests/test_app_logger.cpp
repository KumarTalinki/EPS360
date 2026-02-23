// Tests for EPS360 AppLogger utility functions:
//   GetMachineName(), GetCurrentUser(), GetTimestamp()

#include <gtest/gtest.h>
#include "AppLogger.h"
#include <string>
#include <cctype>

// ── GetMachineName ────────────────────────────────────────────────────────────

TEST(GetMachineName, NonEmpty)
{
    EXPECT_FALSE(EPS360::GetMachineName().empty());
}

TEST(GetMachineName, ConsistentAcrossCalls)
{
    EXPECT_EQ(EPS360::GetMachineName(), EPS360::GetMachineName());
}

TEST(GetMachineName, ContainsOnlyValidChars)
{
    // NetBIOS names: letters, digits, hyphens; up to 15 chars.
    // We just verify no null bytes and reasonable length.
    std::wstring name = EPS360::GetMachineName();
    EXPECT_LE(name.size(), 256u);  // sane upper bound
    for (wchar_t c : name)
        EXPECT_NE(L'\0', c);
}

// ── GetCurrentUser ────────────────────────────────────────────────────────────

TEST(GetCurrentUser, NonEmpty)
{
    EXPECT_FALSE(EPS360::GetCurrentUser().empty());
}

TEST(GetCurrentUser, ConsistentAcrossCalls)
{
    EXPECT_EQ(EPS360::GetCurrentUser(), EPS360::GetCurrentUser());
}

TEST(GetCurrentUser, ContainsNoBinaryNulls)
{
    std::wstring user = EPS360::GetCurrentUser();
    for (wchar_t c : user)
        EXPECT_NE(L'\0', c);
}

// ── GetTimestamp ──────────────────────────────────────────────────────────────
// Expected format: "YYYY-MM-DD HH:MM:SS.mmm"  (23 chars)

TEST(GetTimestamp, NonEmpty)
{
    EXPECT_FALSE(EPS360::GetTimestamp().empty());
}

TEST(GetTimestamp, Length)
{
    // "YYYY-MM-DD HH:MM:SS.mmm" = 23 chars
    EXPECT_EQ(23u, EPS360::GetTimestamp().size());
}

TEST(GetTimestamp, DateSeparators)
{
    std::wstring ts = EPS360::GetTimestamp();
    EXPECT_EQ(L'-', ts[4]);
    EXPECT_EQ(L'-', ts[7]);
}

TEST(GetTimestamp, DateTimeSeparator)
{
    std::wstring ts = EPS360::GetTimestamp();
    EXPECT_EQ(L' ', ts[10]);
}

TEST(GetTimestamp, TimeSeparators)
{
    std::wstring ts = EPS360::GetTimestamp();
    EXPECT_EQ(L':', ts[13]);
    EXPECT_EQ(L':', ts[16]);
}

TEST(GetTimestamp, MillisecondDot)
{
    std::wstring ts = EPS360::GetTimestamp();
    EXPECT_EQ(L'.', ts[19]);
}

TEST(GetTimestamp, DigitsAtExpectedPositions)
{
    std::wstring ts = EPS360::GetTimestamp();
    // Year, month, day, hour, min, sec, ms
    for (int i : { 0,1,2,3, 5,6, 8,9, 11,12, 14,15, 17,18, 20,21,22 })
        EXPECT_TRUE(iswdigit(ts[i]))
            << "Non-digit at position " << i << " in timestamp";
}

TEST(GetTimestamp, MonthInRange)
{
    std::wstring ts = EPS360::GetTimestamp();
    int month = _wtoi(ts.substr(5, 2).c_str());
    EXPECT_GE(month, 1);
    EXPECT_LE(month, 12);
}

TEST(GetTimestamp, DayInRange)
{
    std::wstring ts = EPS360::GetTimestamp();
    int day = _wtoi(ts.substr(8, 2).c_str());
    EXPECT_GE(day, 1);
    EXPECT_LE(day, 31);
}

TEST(GetTimestamp, HourInRange)
{
    std::wstring ts = EPS360::GetTimestamp();
    int hour = _wtoi(ts.substr(11, 2).c_str());
    EXPECT_GE(hour, 0);
    EXPECT_LE(hour, 23);
}

TEST(GetTimestamp, SecondInRange)
{
    std::wstring ts = EPS360::GetTimestamp();
    int sec = _wtoi(ts.substr(17, 2).c_str());
    EXPECT_GE(sec, 0);
    EXPECT_LE(sec, 59);
}

TEST(GetTimestamp, IncreaseOverTime)
{
    std::wstring ts1 = EPS360::GetTimestamp();
    Sleep(1100);
    std::wstring ts2 = EPS360::GetTimestamp();
    EXPECT_LT(ts1, ts2);
}
