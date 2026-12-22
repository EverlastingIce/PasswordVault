#include <gtest/gtest.h>

#include <string>

#include "PasswordStrength.h"

namespace
{
    constexpr std::string_view RED{"\x1b[31m"};
    constexpr std::string_view YELLOW{"\x1b[33m"};
    constexpr std::string_view GREEN{"\x1b[32m"};
    constexpr std::string_view RESET{"\x1b[0m"};
}

TEST(PasswordStrengthTest, EmptyPasswordIsWeakLengthAndWeakContent)
{
    const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("");

    EXPECT_EQ(strength.length, 0u);
    EXPECT_EQ(strength.lengthLevel, Cli::StrengthLevel::Weak);
    EXPECT_EQ(strength.categoryCount, 0u);
    EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Weak);
    EXPECT_FALSE(strength.hasLetters);
    EXPECT_FALSE(strength.hasNumbers);
    EXPECT_FALSE(strength.hasSymbols);
}

TEST(PasswordStrengthTest, LengthUnderEightIsWeakRed)
{
    const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abc123!");

    EXPECT_EQ(strength.length, 7u);
    EXPECT_EQ(strength.lengthLevel, Cli::StrengthLevel::Weak);
    EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[31mWeak\x1b[0m (7 characters)");
}

TEST(PasswordStrengthTest, LengthEightToTwelveIsMediumYellow)
{
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcdefgh");
        EXPECT_EQ(strength.length, 8u);
        EXPECT_EQ(strength.lengthLevel, Cli::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[33mMedium\x1b[0m (8 characters)");
    }
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcdefghijkl");
        EXPECT_EQ(strength.length, 12u);
        EXPECT_EQ(strength.lengthLevel, Cli::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[33mMedium\x1b[0m (12 characters)");
    }
}

TEST(PasswordStrengthTest, LengthAboveTwelveIsGoodGreen)
{
    const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcdefghijklm");

    EXPECT_EQ(strength.length, 13u);
    EXPECT_EQ(strength.lengthLevel, Cli::StrengthLevel::Strong);
    EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[32mGood\x1b[0m (13 characters)");
}

TEST(PasswordStrengthTest, SingleCategoryIsWeakRed)
{
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcdefgh");
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (1/3 types: letters)");
    }
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("12345678");
        EXPECT_FALSE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (1/3 types: numbers)");
    }
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("!@#$%^&*");
        EXPECT_FALSE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_TRUE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (1/3 types: symbols)");
    }
}

TEST(PasswordStrengthTest, TwoCategoriesIsMediumYellow)
{
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcd1234");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (2/3 types: letters, numbers)");
    }
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcd!!!!");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (2/3 types: letters, symbols)");
    }
    {
        const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("1234!!!!");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (2/3 types: numbers, symbols)");
    }
}

TEST(PasswordStrengthTest, AllThreeCategoriesIsStrongGreen)
{
    const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("abcd1234!");

    EXPECT_EQ(strength.categoryCount, 3u);
    EXPECT_EQ(strength.contentLevel, Cli::StrengthLevel::Strong);
    EXPECT_EQ(Cli::formatContentStrength(strength),
        "Content: \x1b[32mStrong\x1b[0m (3/3 types: letters, numbers, symbols)");
}

TEST(PasswordStrengthTest, EmptyPasswordFormatsCategoriesAsNone)
{
    const Cli::PasswordStrength strength = Cli::evaluatePasswordStrength("");

    EXPECT_EQ(Cli::formatContentStrength(strength),
        "Content: \x1b[31mWeak\x1b[0m (0/3 types: none)");
}

TEST(PasswordStrengthTest, LengthAndContentAreScoredIndependently)
{
    const Cli::PasswordStrength longButSingleCategory = Cli::evaluatePasswordStrength("abcdefghijklmnop");
    EXPECT_EQ(longButSingleCategory.lengthLevel, Cli::StrengthLevel::Strong);
    EXPECT_EQ(longButSingleCategory.contentLevel, Cli::StrengthLevel::Weak);

    const Cli::PasswordStrength shortButAllCategories = Cli::evaluatePasswordStrength("a1!");
    EXPECT_EQ(shortButAllCategories.lengthLevel, Cli::StrengthLevel::Weak);
    EXPECT_EQ(shortButAllCategories.contentLevel, Cli::StrengthLevel::Strong);
}
