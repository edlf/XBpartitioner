#define NOMINMAX
#include "dialogs.hpp"

namespace fatxgui
{

namespace
{

// The last lines of a confirmation before writing
std::vector<std::string> write_warning(const Source &src)
{
    if (src.type == Source::DRIVE)
    {
        return {"This writes to the drive itself, not a copy: back it up first.", "Close FATXplorer or anything else that has the drive open."};
    }
    return {"Make sure nothing else has the image open."};
}

} // namespace

void Dialogs::Ask(DialogText text, std::unique_ptr<DialogAction> action)
{
    m_open = true;
    m_text = std::move(text);
    m_text.second_button.clear();
    m_action = std::move(action);
    m_second_action.reset();
}

void Dialogs::Choose(DialogText text, std::unique_ptr<DialogAction> first, std::unique_ptr<DialogAction> second)
{
    m_open = true;
    m_text = std::move(text);
    m_action = std::move(first);
    m_second_action = std::move(second);
}

void Dialogs::Tell(const std::string &title, std::vector<std::string> lines)
{
    Ask(DialogText{title, std::move(lines), std::string()}, nullptr);
}

void Dialogs::Answer(int button)
{
    m_open = false;
    std::unique_ptr<DialogAction> first = std::move(m_action);
    std::unique_ptr<DialogAction> second = std::move(m_second_action);
    DialogAction *chosen = (button == 1) ? first.get() : (button == 2) ? second.get() : nullptr;
    if (chosen != nullptr)
    {
        chosen->Run();
    }
}

std::vector<std::string> with_warning(std::vector<std::string> lines, const Source &src)
{
    for (const std::string &line : write_warning(src))
    {
        lines.push_back(line);
    }
    return lines;
}

} // namespace fatxgui
