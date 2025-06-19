#include "file_preview.hpp"

#include "text.hpp"

namespace fatxgui
{

namespace
{

const size_t BYTES_PER_LINE = 16;

// No control bytes but tabs and line ends
bool looks_like_text(const std::vector<unsigned char> &data)
{
    for (const unsigned char byte : data)
    {
        if (byte < 0x20 && byte != '\t' && byte != '\r' && byte != '\n' && byte != '\f')
        {
            return false;
        }
    }
    return true;
}

std::string with_windows_line_ends(const std::vector<unsigned char> &data)
{
    std::string text;
    for (const unsigned char byte : data)
    {
        if (byte == '\n')
        {
            text += "\r\n";
        }
        else if (byte != '\r')
        {
            text += (char)byte;
        }
    }
    return text;
}

// "00000010  58 42 45 48 ...  XBEH..."
std::string hex_line(const std::vector<unsigned char> &data, size_t start)
{
    std::string hex;
    std::string letters;
    for (size_t i = start; i < start + BYTES_PER_LINE; i++)
    {
        if (i >= data.size())
        {
            hex += "   ";
            continue;
        }
        hex += format("%02X ", data[i]);
        letters += data[i] >= 0x20 && data[i] < 0x7F ? (char)data[i] : '.';
    }
    return format("%08X  ", (unsigned int)start) + hex + " " + letters + "\r\n";
}

} // namespace

std::string preview_text(const std::vector<unsigned char> &data)
{
    if (looks_like_text(data))
    {
        return with_windows_line_ends(data);
    }
    std::string dump;
    for (size_t start = 0; start < data.size(); start += BYTES_PER_LINE)
    {
        dump += hex_line(data, start);
    }
    return dump;
}

} // namespace fatxgui
