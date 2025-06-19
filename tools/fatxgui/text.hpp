#ifndef FATXGUI_TEXT_HPP_
#define FATXGUI_TEXT_HPP_

// Sizes and names as the UI writes them

#include <stdint.h>
#include <string>

namespace fatxgui
{

std::string utf8(const std::wstring &text);
#ifdef __GNUC__
__attribute__((format(printf, 1, 2)))
#endif
std::string format(const char *fmt, ...);
// "1823.50 MB", like fatxtool
std::string megabytes_text(uint64_t lba);
// "931.51 GB"
std::string size_text(uint64_t bytes);
// "Partition 6 (F)", or "Partition" for a partition image
std::string partition_name(int index);
// "45 s", "3 min 20 s", "2 h 5 min"
std::string duration_text(uint64_t seconds);
// A copy's "12.00 MB of 1.00 GB, 4.00 MB/s, about 4 min 13 s left"; the speed
// and time only after a second of it
std::string transfer_text(uint64_t done, uint64_t total, double seconds);

} // namespace fatxgui

#endif // FATXGUI_TEXT_HPP_
