#include <gtest/gtest.h>

#include <string>

#include "PasswordPattern.h"
#include "PasswordPatternText.h"
#include "PasswordStrength.h"

TEST(PasswordPatternTest, EmptyAndUnpatternedPasswordsHaveNoWarnings)
{
    EXPECT_FALSE(Core::checkPasswordPatterns("").hasWarnings());
    EXPECT_FALSE(Core::checkPasswordPatterns("Tr7!vQ9@xLp2#Ez").hasWarnings());
}

TEST(PasswordPatternTest, DetectsCommonPasswordsCaseInsensitive)
{
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("Password");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "Password");
        EXPECT_EQ(result.warnings[0].message, "Contains a common password or word");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("xxADMINxx");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "ADMIN");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("MyWelcome");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "Welcome");
    }
}

TEST(PasswordPatternTest, DetectsLeetspeakCommonPasswords)
{
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("p@ssw0rd");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "p@ssw0rd");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("4dm1n");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "4dm1n");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("s3cr3t!");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "s3cr3t");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("l3tm31n");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "l3tm31n");
    }
}

TEST(PasswordPatternTest, DetectsSequentialCharacters)
{
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("xabcdy");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind,
            Core::PasswordPatternKind::SequentialCharacters);
        EXPECT_EQ(result.warnings[0].matchedText, "abcd");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("x9876y");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind,
            Core::PasswordPatternKind::SequentialCharacters);
        EXPECT_EQ(result.warnings[0].matchedText, "9876");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("aBcDe");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind,
            Core::PasswordPatternKind::SequentialCharacters);
        EXPECT_EQ(result.warnings[0].matchedText, "aBcDe");
    }
    EXPECT_FALSE(Core::checkPasswordPatterns("abc").hasWarnings());
    EXPECT_FALSE(Core::checkPasswordPatterns("123").hasWarnings());
}

TEST(PasswordPatternTest, DetectsKeyboardWalks)
{
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("asdfgh");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::KeyboardWalk);
        EXPECT_EQ(result.warnings[0].matchedText, "asdfgh");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("zxcvbn");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::KeyboardWalk);
        EXPECT_EQ(result.warnings[0].matchedText, "zxcvbn");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("ytrewq");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::KeyboardWalk);
        EXPECT_EQ(result.warnings[0].matchedText, "ytrewq");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("1qaz2wsx");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::KeyboardWalk);
        EXPECT_EQ(result.warnings[0].matchedText, "1qaz2wsx");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("xkasdfghz");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::KeyboardWalk);
        EXPECT_EQ(result.warnings[0].matchedText, "asdfgh");
    }
}

TEST(PasswordPatternTest, DetectsRepeatedCharacters)
{
    for (const std::string password : {"xaaay", "x111y", "x!!!y"})
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns(password);
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind,
            Core::PasswordPatternKind::RepeatedCharacters);
        EXPECT_EQ(result.warnings[0].matchedText, password.substr(1, 3));
    }
    EXPECT_FALSE(Core::checkPasswordPatterns("aa").hasWarnings());
}

TEST(PasswordPatternTest, DetectsRepeatedChunks)
{
    for (const std::string password : {"xabcabcy", "x123123y", "xabababy", "zupazupa"})
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns(password);
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::RepeatedChunk);
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("xabababy");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].matchedText, "ababab");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("zupazupa");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].matchedText, "zupazupa");
    }
    EXPECT_FALSE(Core::checkPasswordPatterns("abab").hasWarnings());
}

TEST(PasswordPatternTest, DetectsCommonYears)
{
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("x1990y");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::YearOrDate);
        EXPECT_EQ(result.warnings[0].matchedText, "1990");
        EXPECT_EQ(result.warnings[0].message, "Contains a common year");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("x2099y");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::YearOrDate);
        EXPECT_EQ(result.warnings[0].matchedText, "2099");
    }
    EXPECT_FALSE(Core::checkPasswordPatterns("x1989y").hasWarnings());
    EXPECT_FALSE(Core::checkPasswordPatterns("x2100y").hasWarnings());
}

TEST(PasswordPatternTest, DetectsDateLikePatterns)
{
    for (const std::string password : {"x01011990y", "x31122099y", "x12251995y"})
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns(password);
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::YearOrDate);
        EXPECT_EQ(result.warnings[0].matchedText, password.substr(1, 8));
        EXPECT_EQ(result.warnings[0].message, "Contains a date-like pattern");
    }
    {
        const Core::PasswordPatternResult result =
            Core::checkPasswordPatterns("x32131995y");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::YearOrDate);
        EXPECT_EQ(result.warnings[0].matchedText, "1995");
        EXPECT_EQ(result.warnings[0].message, "Contains a common year");
    }
}

TEST(PasswordPatternTest, ResolvesOverlappingDetections)
{
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("qwerty");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "qwerty");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("123456");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
        EXPECT_EQ(result.warnings[0].matchedText, "123456");
    }
    {
        const Core::PasswordPatternResult result = Core::checkPasswordPatterns("aaaaaa");
        ASSERT_EQ(result.warnings.size(), 1u);
        EXPECT_EQ(result.warnings[0].kind,
            Core::PasswordPatternKind::RepeatedCharacters);
        EXPECT_EQ(result.warnings[0].matchedText, "aaaaaa");
    }
}

TEST(PasswordPatternTest, ReportsWarningsInPositionOrder)
{
    const Core::PasswordPatternResult result =
        Core::checkPasswordPatterns("password9876");

    ASSERT_EQ(result.warnings.size(), 2u);
    EXPECT_EQ(result.warnings[0].kind, Core::PasswordPatternKind::CommonPassword);
    EXPECT_EQ(result.warnings[0].matchedText, "password");
    EXPECT_EQ(result.warnings[1].kind,
        Core::PasswordPatternKind::SequentialCharacters);
    EXPECT_EQ(result.warnings[1].matchedText, "9876");
}

TEST(PasswordPatternTest, DoesNotChangePasswordStrength)
{
    const std::string password = "Qwerty123!";
    const Core::PasswordStrength before = Core::evaluatePasswordStrength(password);
    const Core::PasswordPatternResult result = Core::checkPasswordPatterns(password);
    const Core::PasswordStrength after = Core::evaluatePasswordStrength(password);

    EXPECT_TRUE(result.hasWarnings());
    EXPECT_EQ(before, after);
    EXPECT_EQ(before.lengthLevel, Core::StrengthLevel::Medium);
    EXPECT_EQ(before.contentLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(before.caseLevel, Core::StrengthLevel::Strong);
}

TEST(PasswordPatternTest, FormatsPatternWarningSummary)
{
    EXPECT_EQ(Core::formatPatternWarning(Core::checkPasswordPatterns("")),
        "Pattern: None");
    EXPECT_EQ(Core::formatPatternWarning(
        Core::checkPasswordPatterns("Tr7!vQ9@xLp2#Ez")), "Pattern: None");
    EXPECT_EQ(Core::formatPatternWarning(Core::checkPasswordPatterns("p@ssw0rd")),
        "Pattern: Warning (Contains a common password or word)");
    EXPECT_EQ(Core::formatPatternWarning(Core::checkPasswordPatterns("password9876")),
        "Pattern: Warning (Contains a common password or word (+1 more))");
    EXPECT_EQ(Core::formatPatternWarning(Core::checkPasswordPatterns("password"), "[", "]"),
        "Pattern: [Warning (Contains a common password or word)]");
}
