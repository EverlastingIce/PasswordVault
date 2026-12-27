#include "Base64.h"

#include <stdexcept>

namespace Safe
{
    constexpr std::string_view BASE64_ALPHABET{
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

    ////////////////////////////////////////////////////////////////////////////////
    static int base64Value(char character) noexcept
    {
        if (character >= 'A' && character <= 'Z')
        {
            return character - 'A';
        }
        if (character >= 'a' && character <= 'z')
        {
            return character - 'a' + 26;
        }
        if (character >= '0' && character <= '9')
        {
            return character - '0' + 52;
        }
        if (character == '+')
        {
            return 62;
        }
        if (character == '/')
        {
            return 63;
        }
        return -1;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string base64Encode(const std::uint8_t* data, std::size_t size)
    {
        std::string encoded;
        encoded.reserve(((size + 2) / 3) * 4);

        for (std::size_t index = 0; index < size; index += 3)
        {
            const std::uint32_t first = data[index];
            const std::uint32_t second = (index + 1 < size) ? data[index + 1] : 0;
            const std::uint32_t third = (index + 2 < size) ? data[index + 2] : 0;
            const std::uint32_t triple = (first << 16) | (second << 8) | third;

            encoded.push_back(BASE64_ALPHABET[(triple >> 18) & 0x3F]);
            encoded.push_back(BASE64_ALPHABET[(triple >> 12) & 0x3F]);
            encoded.push_back(index + 1 < size ? BASE64_ALPHABET[(triple >> 6) & 0x3F] : '=');
            encoded.push_back(index + 2 < size ? BASE64_ALPHABET[triple & 0x3F] : '=');
        }

        return encoded;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::vector<std::uint8_t> base64Decode(std::string_view text, const std::string& fieldName)
    {
        const std::string invalidMessage = "Safe file field [" + fieldName + "] is not valid base64";
        if (text.size() % 4 != 0)
        {
            throw std::runtime_error(invalidMessage);
        }

        std::vector<std::uint8_t> decoded;
        decoded.reserve((text.size() / 4) * 3);

        for (std::size_t index = 0; index < text.size(); index += 4)
        {
            const int first = base64Value(text[index]);
            const int second = base64Value(text[index + 1]);
            if (first < 0 || second < 0)
            {
                throw std::runtime_error(invalidMessage);
            }

            const bool paddedThird = text[index + 2] == '=';
            const bool paddedFourth = text[index + 3] == '=';
            if (paddedThird && !paddedFourth)
            {
                throw std::runtime_error(invalidMessage);
            }
            if ((paddedThird || paddedFourth) && index + 4 != text.size())
            {
                throw std::runtime_error(invalidMessage);
            }

            int third = 0;
            int fourth = 0;
            if (!paddedThird)
            {
                third = base64Value(text[index + 2]);
                if (third < 0)
                {
                    throw std::runtime_error(invalidMessage);
                }
            }
            if (!paddedFourth)
            {
                fourth = base64Value(text[index + 3]);
                if (fourth < 0)
                {
                    throw std::runtime_error(invalidMessage);
                }
            }

            if (paddedThird && (second & 0x0F) != 0)
            {
                throw std::runtime_error(invalidMessage);
            }
            if (paddedFourth && !paddedThird && (third & 0x03) != 0)
            {
                throw std::runtime_error(invalidMessage);
            }

            decoded.push_back(static_cast<std::uint8_t>((first << 2) | (second >> 4)));
            if (!paddedThird)
            {
                decoded.push_back(static_cast<std::uint8_t>(((second & 0x0F) << 4) | (third >> 2)));
            }
            if (!paddedFourth)
            {
                decoded.push_back(static_cast<std::uint8_t>(((third & 0x03) << 6) | fourth));
            }
        }

        return decoded;
    }
}
