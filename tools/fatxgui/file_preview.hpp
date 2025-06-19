#ifndef FATXGUI_FILE_PREVIEW_HPP_
#define FATXGUI_FILE_PREVIEW_HPP_

// What the viewer shows for a file's start: the text, or a hex dump

#include <string>
#include <vector>

namespace fatxgui
{

// Lines end in "\r\n", as an edit control takes them
std::string preview_text(const std::vector<unsigned char> &data);

} // namespace fatxgui

#endif // FATXGUI_FILE_PREVIEW_HPP_
