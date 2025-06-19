#include "text.hpp"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include <stdarg.h>
#include <stdio.h>

#include "pc_image.hpp" // partition_letter

namespace fatxgui
{

std::string utf8(const std::wstring &text)
{
    if (text.empty())
    {
        return std::string();
    }
#ifdef _WIN32
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string out(length, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &out[0], length, nullptr, nullptr);
    return out;
#else
    // wchar_t is UTF-32 here
    std::string out;
    for (const wchar_t c : text)
    {
        const uint32_t code = (uint32_t)c;
        if (code < 0x80)
        {
            out += (char)code;
        }
        else if (code < 0x800)
        {
            out += (char)(0xC0 | (code >> 6));
            out += (char)(0x80 | (code & 0x3F));
        }
        else if (code < 0x10000)
        {
            out += (char)(0xE0 | (code >> 12));
            out += (char)(0x80 | ((code >> 6) & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        }
        else
        {
            out += (char)(0xF0 | (code >> 18));
            out += (char)(0x80 | ((code >> 12) & 0x3F));
            out += (char)(0x80 | ((code >> 6) & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        }
    }
    return out;
#endif
}

std::string format(const char *fmt, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    return buffer;
}

// "1823.50 MB", like fatxtool
std::string megabytes_text(uint64_t lba)
{
    const uint64_t bytes = lba * HDD_SECTOR_SIZE;
    return format("%llu.%02llu MB", (unsigned long long)(bytes >> 20), (unsigned long long)(((bytes % (1 << 20)) * 100) >> 20));
}

// "931.51 GB"
std::string size_text(uint64_t bytes)
{
    static const char *units[] = {"bytes", "KB", "MB", "GB", "TB"};
    double value = (double)bytes;
    int unit = 0;
    while (value >= 1024.0 && unit < 4)
    {
        value /= 1024.0;
        unit++;
    }
    return unit == 0 ? format("%llu bytes", (unsigned long long)bytes) : format("%.2f %s", value, units[unit]);
}

std::string duration_text(uint64_t seconds)
{
    if (seconds >= 3600)
    {
        return format("%llu h %llu min", (unsigned long long)(seconds / 3600), (unsigned long long)(seconds % 3600 / 60));
    }
    if (seconds >= 60)
    {
        return format("%llu min %llu s", (unsigned long long)(seconds / 60), (unsigned long long)(seconds % 60));
    }
    return format("%llu s", (unsigned long long)seconds);
}

std::string transfer_text(uint64_t done, uint64_t total, double seconds)
{
    std::string text = size_text(done) + " of " + size_text(total);
    if (seconds < 1.0 || done == 0 || done > total)
    {
        return text;
    }
    const double per_second = (double)done / seconds;
    const uint64_t left = (uint64_t)((double)(total - done) / per_second + 0.5);
    return text + ", " + size_text((uint64_t)per_second) + "/s, about " + duration_text(left) + " left";
}

std::string partition_name(int index)
{
    return index < 0 ? std::string("Partition") : format("Partition %d (%c)", index + 1, partition_letter(index));
}

} // namespace fatxgui
