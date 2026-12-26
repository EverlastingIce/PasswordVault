#include "PasswordPattern.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Core
{
    static constexpr std::string_view WARNING_COMMON_PASSWORD{
        "Contains a common password or word"};
    static constexpr std::string_view WARNING_SEQUENTIAL{
        "Contains a sequential character run"};
    static constexpr std::string_view WARNING_KEYBOARD_WALK{
        "Contains a keyboard walk"};
    static constexpr std::string_view WARNING_REPEATED_CHARACTERS{
        "Contains repeated characters"};
    static constexpr std::string_view WARNING_REPEATED_CHUNK{
        "Contains a repeated chunk"};
    static constexpr std::string_view WARNING_COMMON_YEAR{
        "Contains a common year"};
    static constexpr std::string_view WARNING_DATE_LIKE{
        "Contains a date-like pattern"};

    static constexpr std::string_view COMMON_WORDS[]{
        "password", "admin", "administrator", "welcome", "letmein", "secret",
        "changeme", "qwerty", "abc123", "123456", "12345678", "123456789",
        "1234567890", "qwerty123", "iloveyou", "monkey", "dragon", "football",
        "baseball", "master", "sunshine", "princess", "shadow", "superman",
        "trustno1", "starwars", "whatever", "freedom", "hello", "guest", "login",
        "computer", "internet", "samsung", "google", "microsoft", "apple",
        "summer", "winter", "spring", "autumn", "michael", "jennifer", "jessica",
        "ashley", "daniel", "charlie", "robert", "thomas", "jordan", "hunter",
        "soccer", "hockey", "batman", "access", "flower", "cheese", "cookie",
        "coffee", "banana", "orange", "purple", "yellow", "maggie", "pepper",
        "buster", "tigger", "ginger", "michelle", "nicole", "amanda", "samantha",
        "matthew", "andrew", "joshua", "nothing"
    };

    static constexpr std::string_view KEYBOARD_ROWS[]{
        "1234567890",
        "qwertyuiop",
        "asdfghjkl;",
        "zxcvbnm,./"
    };

    struct PatternRange
    {
        std::size_t start{};
        std::size_t end{};
    };

    struct PatternMatch
    {
        std::size_t start{};
        std::size_t end{};
        PasswordPatternWarning warning;
    };

    struct KeyPosition
    {
        int row{};
        int column{};
    };

    ////////////////////////////////////////////////////////////////////////////////
    static char asciiLower(char character)
    {
        if (character >= 'A' && character <= 'Z')
        {
            return static_cast<char>(character - 'A' + 'a');
        }
        return character;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isAsciiDigit(char character)
    {
        return character >= '0' && character <= '9';
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isAsciiLetter(char character)
    {
        return (character >= 'a' && character <= 'z') ||
            (character >= 'A' && character <= 'Z');
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string lowercase(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (const char character : text)
        {
            result.push_back(asciiLower(character));
        }
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static char leetReplacement(char character)
    {
        switch (character)
        {
        case '@':
        case '4':
            return 'a';
        case '8':
            return 'b';
        case '3':
            return 'e';
        case '6':
        case '9':
            return 'g';
        case '1':
        case '!':
            return 'i';
        case '0':
            return 'o';
        case '$':
        case '5':
            return 's';
        case '7':
        case '+':
            return 't';
        case '2':
            return 'z';
        default:
            return character;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string normalizeLeetspeak(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (const char character : text)
        {
            result.push_back(leetReplacement(asciiLower(character)));
        }
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool overlapsAccepted(const std::vector<PatternMatch>& accepted,
        std::size_t start, std::size_t end)
    {
        for (const PatternMatch& match : accepted)
        {
            if (start < match.end && match.start < end)
            {
                return true;
            }
        }
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void acceptMatch(std::vector<PatternMatch>& accepted, std::size_t start,
        std::size_t end, PasswordPatternKind kind, std::string_view message,
        std::string_view password)
    {
        if (start >= end || overlapsAccepted(accepted, start, end))
        {
            return;
        }
        accepted.push_back({start, end, {kind,
            std::string(password.substr(start, end - start)), std::string(message)}});
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isAlphabeticWord(std::string_view word)
    {
        for (const char character : word)
        {
            if (character < 'a' || character > 'z')
            {
                return false;
            }
        }
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void collectCommonWordMatches(std::string_view password,
        std::vector<PatternMatch>& accepted)
    {
        const std::string rawLower = lowercase(password);
        const std::string normalized = normalizeLeetspeak(password);
        std::vector<PatternMatch> candidates;

        for (const std::string_view word : COMMON_WORDS)
        {
            std::size_t position = rawLower.find(word, 0);
            while (position != std::string::npos)
            {
                const std::size_t end = position + word.size();
                candidates.push_back({position, end, {PasswordPatternKind::CommonPassword,
                    std::string(password.substr(position, word.size())),
                    std::string(WARNING_COMMON_PASSWORD)}});
                position = rawLower.find(word, position + 1);
            }

            if (!isAlphabeticWord(word))
            {
                continue;
            }
            const std::string normalizedWord = normalizeLeetspeak(word);
            position = normalized.find(normalizedWord, 0);
            while (position != std::string::npos)
            {
                const std::size_t end = position + normalizedWord.size();
                candidates.push_back({position, end, {PasswordPatternKind::CommonPassword,
                    std::string(password.substr(position, normalizedWord.size())),
                    std::string(WARNING_COMMON_PASSWORD)}});
                position = normalized.find(normalizedWord, position + 1);
            }
        }

        std::sort(candidates.begin(), candidates.end(),
            [](const PatternMatch& left, const PatternMatch& right)
            {
                if (left.start != right.start)
                {
                    return left.start < right.start;
                }
                if (left.end != right.end)
                {
                    return left.end > right.end;
                }
                return left.warning.matchedText < right.warning.matchedText;
            });

        for (PatternMatch& candidate : candidates)
        {
            if (overlapsAccepted(accepted, candidate.start, candidate.end))
            {
                continue;
            }
            accepted.push_back(std::move(candidate));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static char sequenceKey(char character)
    {
        return asciiLower(character);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool sameSequenceClass(char left, char right)
    {
        return (isAsciiDigit(left) && isAsciiDigit(right)) ||
            (isAsciiLetter(left) && isAsciiLetter(right));
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void collectSequentialRuns(std::string_view password,
        std::vector<PatternMatch>& accepted)
    {
        std::size_t index = 0;
        while (index + 3 < password.size())
        {
            const char first = sequenceKey(password[index]);
            const char second = sequenceKey(password[index + 1]);
            const int step = static_cast<int>(second) - static_cast<int>(first);
            if ((step != 1 && step != -1) ||
                !sameSequenceClass(password[index], password[index + 1]))
            {
                ++index;
                continue;
            }

            std::size_t end = index + 2;
            while (end < password.size())
            {
                const char previous = sequenceKey(password[end - 1]);
                const char current = sequenceKey(password[end]);
                if (!sameSequenceClass(password[end - 1], password[end]) ||
                    static_cast<int>(current) - static_cast<int>(previous) != step)
                {
                    break;
                }
                ++end;
            }

            if (end - index >= 4)
            {
                acceptMatch(accepted, index, end, PasswordPatternKind::SequentialCharacters,
                    WARNING_SEQUENTIAL, password);
            }
            index = end;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool keyboardPosition(char character, KeyPosition& position)
    {
        const char lower = asciiLower(character);
        for (std::size_t row = 0; row < std::size(KEYBOARD_ROWS); ++row)
        {
            const std::size_t index = KEYBOARD_ROWS[row].find(lower);
            if (index != std::string_view::npos)
            {
                position.row = static_cast<int>(row);
                position.column = static_cast<int>(index * 2 + row);
                return true;
            }
        }
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool areKeyboardNeighbors(const KeyPosition& left, const KeyPosition& right)
    {
        const int rowDifference = std::abs(left.row - right.row);
        const int columnDifference = std::abs(left.column - right.column);
        if (rowDifference == 0)
        {
            return columnDifference == 2;
        }
        if (rowDifference == 1)
        {
            return columnDifference <= 2;
        }
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void collectKeyboardWalks(std::string_view password,
        std::vector<PatternMatch>& accepted)
    {
        std::vector<PatternRange> walks;
        std::size_t index = 0;
        while (index + 3 < password.size())
        {
            KeyPosition current{};
            KeyPosition next{};
            if (!keyboardPosition(password[index], current) ||
                !keyboardPosition(password[index + 1], next) ||
                !areKeyboardNeighbors(current, next))
            {
                ++index;
                continue;
            }

            std::size_t end = index + 2;
            KeyPosition previous = next;
            while (end < password.size())
            {
                KeyPosition candidate{};
                if (!keyboardPosition(password[end], candidate) ||
                    !areKeyboardNeighbors(previous, candidate))
                {
                    break;
                }
                previous = candidate;
                ++end;
            }

            if (end - index >= 4)
            {
                if (!walks.empty() && walks.back().end == index)
                {
                    walks.back().end = end;
                }
                else
                {
                    walks.push_back({index, end});
                }
            }
            index = end;
        }

        for (const PatternRange& walk : walks)
        {
            acceptMatch(accepted, walk.start, walk.end, PasswordPatternKind::KeyboardWalk,
                WARNING_KEYBOARD_WALK, password);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void collectRepeatedCharacters(std::string_view password,
        std::vector<PatternMatch>& accepted)
    {
        std::size_t index = 0;
        while (index < password.size())
        {
            std::size_t end = index + 1;
            while (end < password.size() && password[end] == password[index])
            {
                ++end;
            }
            if (end - index >= 3)
            {
                acceptMatch(accepted, index, end,
                    PasswordPatternKind::RepeatedCharacters, WARNING_REPEATED_CHARACTERS,
                    password);
            }
            index = end;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool blocksEqual(const std::string& lower, std::size_t first,
        std::size_t second, std::size_t length)
    {
        for (std::size_t offset = 0; offset < length; ++offset)
        {
            if (lower[first + offset] != lower[second + offset])
            {
                return false;
            }
        }
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void collectRepeatedChunks(std::string_view password,
        std::vector<PatternMatch>& accepted)
    {
        const std::string lower = lowercase(password);
        const std::size_t length = password.size();
        std::size_t index = 0;
        while (index + 6 <= length)
        {
            bool matched = false;
            for (std::size_t blockLength = 2;
                index + blockLength * 2 <= length; ++blockLength)
            {
                if (!blocksEqual(lower, index, index + blockLength, blockLength))
                {
                    continue;
                }

                std::size_t blockCount = 2;
                while (index + (blockCount + 1) * blockLength <= length &&
                    blocksEqual(lower, index, index + blockCount * blockLength, blockLength))
                {
                    ++blockCount;
                }

                const std::size_t end = index + blockCount * blockLength;
                if (end - index >= 6)
                {
                    acceptMatch(accepted, index, end, PasswordPatternKind::RepeatedChunk,
                        WARNING_REPEATED_CHUNK, password);
                    index = end;
                    matched = true;
                    break;
                }
            }
            if (!matched)
            {
                ++index;
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static int parseDigits(std::string_view password, std::size_t start, std::size_t length)
    {
        int value = 0;
        for (std::size_t offset = 0; offset < length; ++offset)
        {
            value = value * 10 + (password[start + offset] - '0');
        }
        return value;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isLeapYear(int year)
    {
        return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isValidCalendarDate(int day, int month, int year)
    {
        if (year < 1900 || year > 2099 || month < 1 || month > 12 || day < 1)
        {
            return false;
        }
        static constexpr int DAYS_PER_MONTH[]{
            31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
        };
        int maximumDay = DAYS_PER_MONTH[month - 1];
        if (month == 2 && isLeapYear(year))
        {
            maximumDay = 29;
        }
        return day <= maximumDay;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isDatePattern(std::string_view password, std::size_t start)
    {
        const int first = parseDigits(password, start, 2);
        const int second = parseDigits(password, start + 2, 2);
        const int year = parseDigits(password, start + 4, 4);
        return isValidCalendarDate(first, second, year) ||
            isValidCalendarDate(second, first, year);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void collectYearOrDatePatterns(std::string_view password,
        std::vector<PatternMatch>& accepted)
    {
        std::size_t index = 0;
        while (index < password.size())
        {
            if (!isAsciiDigit(password[index]))
            {
                ++index;
                continue;
            }
            std::size_t runEnd = index + 1;
            while (runEnd < password.size() && isAsciiDigit(password[runEnd]))
            {
                ++runEnd;
            }

            for (std::size_t start = index; start + 8 <= runEnd; ++start)
            {
                if (isDatePattern(password, start))
                {
                    acceptMatch(accepted, start, start + 8, PasswordPatternKind::YearOrDate,
                        WARNING_DATE_LIKE, password);
                }
            }
            for (std::size_t start = index; start + 4 <= runEnd; ++start)
            {
                const int year = parseDigits(password, start, 4);
                if (year >= 1990 && year <= 2099)
                {
                    acceptMatch(accepted, start, start + 4, PasswordPatternKind::YearOrDate,
                        WARNING_COMMON_YEAR, password);
                }
            }
            index = runEnd;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    PasswordPatternResult checkPasswordPatterns(std::string_view password)
    {
        std::vector<PatternMatch> accepted;
        collectCommonWordMatches(password, accepted);
        collectSequentialRuns(password, accepted);
        collectKeyboardWalks(password, accepted);
        collectRepeatedCharacters(password, accepted);
        collectRepeatedChunks(password, accepted);
        collectYearOrDatePatterns(password, accepted);

        std::sort(accepted.begin(), accepted.end(),
            [](const PatternMatch& left, const PatternMatch& right)
            {
                if (left.start != right.start)
                {
                    return left.start < right.start;
                }
                if (left.warning.kind != right.warning.kind)
                {
                    return static_cast<int>(left.warning.kind) <
                        static_cast<int>(right.warning.kind);
                }
                if (left.end != right.end)
                {
                    return left.end > right.end;
                }
                return left.warning.message < right.warning.message;
            });

        PasswordPatternResult result;
        result.warnings.reserve(accepted.size());
        for (PatternMatch& match : accepted)
        {
            result.warnings.push_back(std::move(match.warning));
        }
        return result;
    }
}
