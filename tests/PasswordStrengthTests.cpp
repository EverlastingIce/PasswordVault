#include <gtest/gtest.h>

#include <cctype>
#include <set>
#include <string>
#include <string_view>

#include "PasswordGenerator.h"
#include "PasswordStrength.h"
#include "PasswordStrengthDisplay.h"
#include "PasswordStrengthText.h"

namespace
{
    constexpr std::string_view RED{"\x1b[31m"};
    constexpr std::string_view YELLOW{"\x1b[33m"};
    constexpr std::string_view GREEN{"\x1b[32m"};
    constexpr std::string_view RESET{"\x1b[0m"};
}

TEST(PasswordStrengthTest, EmptyPasswordIsWeakLengthAndWeakContent)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("");

    EXPECT_EQ(strength.length, 0u);
    EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Weak);
    EXPECT_EQ(strength.categoryCount, 0u);
    EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
    EXPECT_FALSE(strength.hasLetters);
    EXPECT_FALSE(strength.hasNumbers);
    EXPECT_FALSE(strength.hasSymbols);
}

TEST(PasswordStrengthTest, LengthUnderEightIsWeakRed)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abc123!");

    EXPECT_EQ(strength.length, 7u);
    EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Weak);
    EXPECT_EQ(Core::formatLengthStrength(strength), "Length: Weak (7 characters)");
    EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[31mWeak\x1b[0m (7 characters)");
}

TEST(PasswordStrengthTest, LengthEightToTwelveIsMediumYellow)
{
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcdefgh");
        EXPECT_EQ(strength.length, 8u);
        EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Core::formatLengthStrength(strength), "Length: Medium (8 characters)");
        EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[33mMedium\x1b[0m (8 characters)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcdefghijkl");
        EXPECT_EQ(strength.length, 12u);
        EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Core::formatLengthStrength(strength), "Length: Medium (12 characters)");
        EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[33mMedium\x1b[0m (12 characters)");
    }
}

TEST(PasswordStrengthTest, LengthAboveTwelveIsGoodGreen)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcdefghijklm");

    EXPECT_EQ(strength.length, 13u);
    EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(Core::formatLengthStrength(strength), "Length: Good (13 characters)");
    EXPECT_EQ(Cli::formatLengthStrength(strength), "Length: \x1b[32mGood\x1b[0m (13 characters)");
}

TEST(PasswordStrengthTest, SingleCategoryIsWeakRed)
{
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcdefgh");
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Core::formatContentStrength(strength), "Content: Weak (1/3 types: letters)");
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (1/3 types: letters)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("12345678");
        EXPECT_FALSE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (1/3 types: numbers)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("!@#$%^&*");
        EXPECT_FALSE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_TRUE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (1/3 types: symbols)");
    }
}

TEST(PasswordStrengthTest, TwoCategoriesIsMediumYellow)
{
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcd1234");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Core::formatContentStrength(strength),
            "Content: Medium (2/3 types: letters, numbers)");
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (2/3 types: letters, numbers)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcd!!!!");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (2/3 types: letters, symbols)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("1234!!!!");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (2/3 types: numbers, symbols)");
    }
}

TEST(PasswordStrengthTest, AllThreeCategoriesIsStrongGreen)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcd1234!");

    EXPECT_EQ(strength.categoryCount, 3u);
    EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(Core::formatContentStrength(strength),
        "Content: Strong (3/3 types: letters, numbers, symbols)");
    EXPECT_EQ(Cli::formatContentStrength(strength),
        "Content: \x1b[32mStrong\x1b[0m (3/3 types: letters, numbers, symbols)");
}

TEST(PasswordStrengthTest, EmptyPasswordFormatsCategoriesAsNone)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("");

    EXPECT_EQ(Core::formatContentStrength(strength), "Content: Weak (0/3 types: none)");
    EXPECT_EQ(Cli::formatContentStrength(strength),
        "Content: \x1b[31mWeak\x1b[0m (0/3 types: none)");
}

TEST(PasswordStrengthTest, LengthAndContentAreScoredIndependently)
{
    const Core::PasswordStrength longButSingleCategory = Core::evaluatePasswordStrength("abcdefghijklmnop");
    EXPECT_EQ(longButSingleCategory.lengthLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(longButSingleCategory.contentLevel, Core::StrengthLevel::Weak);

    const Core::PasswordStrength shortButAllCategories = Core::evaluatePasswordStrength("a1!");
    EXPECT_EQ(shortButAllCategories.lengthLevel, Core::StrengthLevel::Weak);
    EXPECT_EQ(shortButAllCategories.contentLevel, Core::StrengthLevel::Strong);
}

TEST(PasswordGeneratorTest, DifficultyLabelsDescribeGenerationRules)
{
    EXPECT_EQ(Core::passwordDifficultyLabel(Core::StrengthLevel::Weak),
        "Weak (7 letters)");
    EXPECT_EQ(Core::passwordDifficultyLabel(Core::StrengthLevel::Medium),
        "Medium (10 letters and numbers)");
    EXPECT_EQ(Core::passwordDifficultyLabel(Core::StrengthLevel::Strong),
        "Strong (16 letters, numbers, and symbols)");
}

TEST(PasswordGeneratorTest, WeakGeneratesLettersOnlyWithWeakStrength)
{
    for (int attempt = 0; attempt < 20; ++attempt)
    {
        const std::string password = Core::generatePassword(Core::StrengthLevel::Weak);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);

        EXPECT_EQ(password.size(), 7u);
        EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        for (const char character : password)
        {
            EXPECT_NE(std::isalpha(static_cast<unsigned char>(character)), 0);
        }
    }
}

TEST(PasswordGeneratorTest, MediumGeneratesLettersAndNumbersWithMediumStrength)
{
    for (int attempt = 0; attempt < 20; ++attempt)
    {
        const std::string password = Core::generatePassword(Core::StrengthLevel::Medium);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);

        EXPECT_EQ(password.size(), 10u);
        EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        for (const char character : password)
        {
            const unsigned char byte = static_cast<unsigned char>(character);
            EXPECT_TRUE(std::isalpha(byte) != 0 || std::isdigit(byte) != 0);
        }
    }
}

TEST(PasswordGeneratorTest, StrongGeneratesAllCategoriesWithStrongStrength)
{
    constexpr std::string_view SYMBOLS{"!@#$%^&*()-_=+[]{};:,.?"};
    for (int attempt = 0; attempt < 20; ++attempt)
    {
        const std::string password = Core::generatePassword(Core::StrengthLevel::Strong);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);

        EXPECT_EQ(password.size(), 16u);
        EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Strong);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Strong);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_TRUE(strength.hasSymbols);
        for (const char character : password)
        {
            const unsigned char byte = static_cast<unsigned char>(character);
            EXPECT_TRUE(std::isalnum(byte) != 0 || SYMBOLS.find(character) != std::string_view::npos);
        }
    }
}

TEST(PasswordGeneratorTest, GeneratedPasswordsAreRandomized)
{
    std::set<std::string> generated;
    for (int attempt = 0; attempt < 10; ++attempt)
    {
        generated.insert(Core::generatePassword(Core::StrengthLevel::Strong));
    }

    EXPECT_GT(generated.size(), 1u);
}
