#include <gtest/gtest.h>

#include <cctype>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "PasswordGenerator.h"
#include "PasswordPattern.h"
#include "PasswordPatternText.h"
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
    EXPECT_FALSE(strength.hasUppercase);
    EXPECT_FALSE(strength.hasLowercase);
    EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Weak);
}

TEST(PasswordStrengthTest, EmptyPasswordFormatsCaseAsNoLetters)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("");

    EXPECT_EQ(Core::formatCaseStrength(strength), "Case: Weak (no letters)");
    EXPECT_EQ(Cli::formatCaseStrength(strength),
        "Case: \x1b[31mWeak\x1b[0m (no letters)");
}

TEST(PasswordStrengthTest, SingleLetterCaseIsWeakRed)
{
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcdefgh");
        EXPECT_TRUE(strength.hasLowercase);
        EXPECT_FALSE(strength.hasUppercase);
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Core::formatCaseStrength(strength), "Case: Weak (lowercase only)");
        EXPECT_EQ(Cli::formatCaseStrength(strength),
            "Case: \x1b[31mWeak\x1b[0m (lowercase only)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("ABCDEFGH");
        EXPECT_FALSE(strength.hasLowercase);
        EXPECT_TRUE(strength.hasUppercase);
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Core::formatCaseStrength(strength), "Case: Weak (uppercase only)");
        EXPECT_EQ(Cli::formatCaseStrength(strength),
            "Case: \x1b[31mWeak\x1b[0m (uppercase only)");
    }
}

TEST(PasswordStrengthTest, BothLetterCasesIsStrongGreen)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("Abcdefgh");

    EXPECT_TRUE(strength.hasUppercase);
    EXPECT_TRUE(strength.hasLowercase);
    EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(Core::formatCaseStrength(strength),
        "Case: Strong (uppercase and lowercase)");
    EXPECT_EQ(Cli::formatCaseStrength(strength),
        "Case: \x1b[32mStrong\x1b[0m (uppercase and lowercase)");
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
        EXPECT_EQ(Core::formatContentStrength(strength),
            "Content: Weak (letters, numbers, symbols)");
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (\x1b[32mletters\x1b[0m, "
            "\x1b[31mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("12345678");
        EXPECT_FALSE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (\x1b[31mletters\x1b[0m, "
            "\x1b[32mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("!@#$%^&*");
        EXPECT_FALSE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_TRUE(strength.hasSymbols);
        EXPECT_EQ(strength.categoryCount, 1u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Weak);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[31mWeak\x1b[0m (\x1b[31mletters\x1b[0m, "
            "\x1b[31mnumbers\x1b[0m, \x1b[32msymbols\x1b[0m)");
    }
}

TEST(PasswordStrengthTest, TwoCategoriesIsMediumYellow)
{
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcd1234");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Core::formatContentStrength(strength),
            "Content: Medium (letters, numbers, symbols)");
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (\x1b[32mletters\x1b[0m, "
            "\x1b[32mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcd!!!!");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (\x1b[32mletters\x1b[0m, "
            "\x1b[31mnumbers\x1b[0m, \x1b[32msymbols\x1b[0m)");
    }
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength("1234!!!!");
        EXPECT_EQ(strength.categoryCount, 2u);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
        EXPECT_EQ(Cli::formatContentStrength(strength),
            "Content: \x1b[33mMedium\x1b[0m (\x1b[31mletters\x1b[0m, "
            "\x1b[32mnumbers\x1b[0m, \x1b[32msymbols\x1b[0m)");
    }
}

TEST(PasswordStrengthTest, AllThreeCategoriesIsStrongGreen)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abcd1234!");

    EXPECT_EQ(strength.categoryCount, 3u);
    EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(Core::formatContentStrength(strength),
        "Content: Strong (letters, numbers, symbols)");
    EXPECT_EQ(Cli::formatContentStrength(strength),
        "Content: \x1b[32mStrong\x1b[0m (\x1b[32mletters\x1b[0m, "
        "\x1b[32mnumbers\x1b[0m, \x1b[32msymbols\x1b[0m)");
}

TEST(PasswordStrengthTest, EmptyPasswordShowsAllCategoriesMissing)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("");

    EXPECT_EQ(Core::formatContentStrength(strength),
        "Content: Weak (letters, numbers, symbols)");
    EXPECT_EQ(Cli::formatContentStrength(strength),
        "Content: \x1b[31mWeak\x1b[0m (\x1b[31mletters\x1b[0m, "
        "\x1b[31mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)");
}

TEST(PasswordStrengthTest, ContentSegmentsMarkEachCategoryPresentOrAbsent)
{
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength("abc123");
    const std::vector<Core::StrengthTextSegment> segments =
        Core::contentStrengthSegments(strength);

    bool foundLetters = false;
    bool foundNumbers = false;
    bool foundSymbols = false;
    for (const Core::StrengthTextSegment& segment : segments)
    {
        if (segment.text == "letters")
        {
            foundLetters = true;
            EXPECT_EQ(segment.style, Core::StrengthTextStyle::Present);
        }
        else if (segment.text == "numbers")
        {
            foundNumbers = true;
            EXPECT_EQ(segment.style, Core::StrengthTextStyle::Present);
        }
        else if (segment.text == "symbols")
        {
            foundSymbols = true;
            EXPECT_EQ(segment.style, Core::StrengthTextStyle::Absent);
        }
    }
    EXPECT_TRUE(foundLetters);
    EXPECT_TRUE(foundNumbers);
    EXPECT_TRUE(foundSymbols);
}

TEST(PasswordStrengthTest, LengthAndContentAreScoredIndependently)
{
    const Core::PasswordStrength longButSingleCategory = Core::evaluatePasswordStrength("abcdefghijklmnop");
    EXPECT_EQ(longButSingleCategory.lengthLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(longButSingleCategory.contentLevel, Core::StrengthLevel::Weak);

    const Core::PasswordStrength shortButAllCategories = Core::evaluatePasswordStrength("a1!");
    EXPECT_EQ(shortButAllCategories.lengthLevel, Core::StrengthLevel::Weak);
    EXPECT_EQ(shortButAllCategories.contentLevel, Core::StrengthLevel::Strong);

    const Core::PasswordStrength longMixedCase = Core::evaluatePasswordStrength("Abcdefgh123!x");
    EXPECT_EQ(longMixedCase.lengthLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(longMixedCase.contentLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(longMixedCase.caseLevel, Core::StrengthLevel::Strong);

    const Core::PasswordStrength mixedContentLowercase = Core::evaluatePasswordStrength("abcdefgh123!");
    EXPECT_EQ(mixedContentLowercase.contentLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(mixedContentLowercase.caseLevel, Core::StrengthLevel::Weak);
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
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Weak);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_FALSE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_TRUE(strength.hasLowercase);
        EXPECT_FALSE(strength.hasUppercase);
        for (const char character : password)
        {
            EXPECT_NE(std::islower(static_cast<unsigned char>(character)), 0);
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
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Strong);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_TRUE(strength.hasUppercase);
        EXPECT_TRUE(strength.hasLowercase);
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
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Strong);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_TRUE(strength.hasSymbols);
        EXPECT_TRUE(strength.hasUppercase);
        EXPECT_TRUE(strength.hasLowercase);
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

TEST(PasswordGeneratorTest, GeneratedPasswordsHaveNoPatternWarnings)
{
    const Core::StrengthLevel difficulties[]{
        Core::StrengthLevel::Weak,
        Core::StrengthLevel::Medium,
        Core::StrengthLevel::Strong
    };
    for (const Core::StrengthLevel difficulty : difficulties)
    {
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            const std::string password = Core::generatePassword(difficulty);
            EXPECT_FALSE(Core::checkPasswordPatterns(password).hasWarnings()) << password;
        }
    }
}

TEST(PasswordGeneratorTest, ComplexGenerationUsesRequestedLengthAndCharacterTypes)
{
    Core::PasswordGenerationOptions options;
    options.length = 12;
    options.includeLowercase = true;
    options.includeUppercase = false;
    options.includeNumbers = true;
    options.includeSymbols = false;

    for (int attempt = 0; attempt < 20; ++attempt)
    {
        const std::string password = Core::generatePassword(options);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);

        EXPECT_EQ(password.size(), 12u);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_FALSE(strength.hasSymbols);
        EXPECT_TRUE(strength.hasLowercase);
        EXPECT_FALSE(strength.hasUppercase);
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Weak);
        for (const char character : password)
        {
            const unsigned char byte = static_cast<unsigned char>(character);
            EXPECT_TRUE(std::islower(byte) != 0 || std::isdigit(byte) != 0);
        }
    }
}

TEST(PasswordGeneratorTest, ComplexGenerationGuaranteesEverySelectedType)
{
    Core::PasswordGenerationOptions options;
    options.length = 4;

    for (int attempt = 0; attempt < 50; ++attempt)
    {
        const std::string password = Core::generatePassword(options);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);

        EXPECT_EQ(password.size(), 4u);
        EXPECT_TRUE(strength.hasLetters);
        EXPECT_TRUE(strength.hasNumbers);
        EXPECT_TRUE(strength.hasSymbols);
        EXPECT_TRUE(strength.hasLowercase);
        EXPECT_TRUE(strength.hasUppercase);
        EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Strong);
        EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Strong);
    }
}

TEST(PasswordGeneratorTest, ComplexGenerationSupportsOnlyUppercaseAndSymbols)
{
    Core::PasswordGenerationOptions options;
    options.length = 8;
    options.includeLowercase = false;
    options.includeUppercase = true;
    options.includeNumbers = false;
    options.includeSymbols = true;

    for (int attempt = 0; attempt < 20; ++attempt)
    {
        const std::string password = Core::generatePassword(options);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);

        EXPECT_EQ(password.size(), 8u);
        EXPECT_TRUE(strength.hasUppercase);
        EXPECT_FALSE(strength.hasLowercase);
        EXPECT_TRUE(strength.hasSymbols);
        EXPECT_FALSE(strength.hasNumbers);
        for (const char character : password)
        {
            const unsigned char byte = static_cast<unsigned char>(character);
            EXPECT_TRUE(std::isupper(byte) != 0 || std::isalnum(byte) == 0);
        }
    }
}

TEST(PasswordGeneratorTest, ComplexGenerationRejectsInvalidOptions)
{
    Core::PasswordGenerationOptions options;
    options.length = 0;
    EXPECT_THROW(static_cast<void>(Core::generatePassword(options)), std::invalid_argument);

    options.length = Core::MAX_GENERATED_PASSWORD_LENGTH + 1;
    EXPECT_THROW(static_cast<void>(Core::generatePassword(options)), std::invalid_argument);

    options.length = Core::DEFAULT_GENERATED_PASSWORD_LENGTH;
    options.includeLowercase = false;
    options.includeUppercase = false;
    options.includeNumbers = false;
    options.includeSymbols = false;
    EXPECT_THROW(static_cast<void>(Core::generatePassword(options)), std::invalid_argument);

    options = {};
    options.length = 3;
    EXPECT_THROW(static_cast<void>(Core::generatePassword(options)), std::invalid_argument);
}

TEST(PasswordGeneratorTest, ComplexGeneratedPasswordsHaveNoPatternWarnings)
{
    Core::PasswordGenerationOptions options;
    options.length = 20;
    for (int attempt = 0; attempt < 50; ++attempt)
    {
        const std::string password = Core::generatePassword(options);
        EXPECT_FALSE(Core::checkPasswordPatterns(password).hasWarnings()) << password;
    }
}

TEST(PasswordPatternDisplayTest, CliFormatsPatternWarningInYellow)
{
    EXPECT_EQ(Cli::formatPatternWarning(Core::checkPasswordPatterns("")),
        "Pattern: None");
    EXPECT_EQ(Cli::formatPatternWarning(Core::checkPasswordPatterns("p@ssw0rd")),
        "Pattern: \x1b[33mWarning (Contains a common password or word)\x1b[0m");
    EXPECT_EQ(Cli::formatPatternWarning(Core::checkPasswordPatterns("password9876")),
        "Pattern: \x1b[33mWarning (Contains a common password or word (+1 more))\x1b[0m");
}
