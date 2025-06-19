// See name_rules.hpp

#include "name_rules.hpp"

#include "fatx_edit.hpp"

namespace fatxgui
{

std::string FolderNameRule::Title() const
{
    return "New folder";
}

std::string FolderNameRule::Label() const
{
    return "Name:";
}

std::string FolderNameRule::ButtonText() const
{
    return "Make";
}

int FolderNameRule::MaxLength() const
{
    return (int)FATX_MAX_NAME_LENGTH;
}

std::string FolderNameRule::Problem(const std::string &name) const
{
    return fatx_name_allowed(name) ? std::string() : std::string(FATX_NAME_RULE);
}

std::string VolumeLabelRule::Title() const
{
    return "Volume label";
}

std::string VolumeLabelRule::Label() const
{
    return "Label:";
}

std::string VolumeLabelRule::ButtonText() const
{
    return "Write label";
}

int VolumeLabelRule::MaxLength() const
{
    return (int)FATX_LABEL_LENGTH;
}

std::string VolumeLabelRule::Problem(const std::string &name) const
{
    return fatx_label_problem(name);
}

std::string FatxRenameRule::Title() const
{
    return "Rename";
}

std::string FatxRenameRule::ButtonText() const
{
    return "Rename";
}

std::string PcNameRule::Title() const
{
    return m_title;
}

std::string PcNameRule::Label() const
{
    return "Name:";
}

std::string PcNameRule::ButtonText() const
{
    return m_button;
}

int PcNameRule::MaxLength() const
{
    return 255;
}

std::string PcNameRule::Problem(const std::string &name) const
{
    const bool allowed = !name.empty() && name != "." && name != ".." && name.find_first_of("\\/:*?\"<>|") == std::string::npos;
    return allowed ? std::string() : std::string("A name can't be empty or hold \\ / : * ? \" < > |.");
}

std::string PatternRule::Title() const
{
    return "Select by pattern";
}

std::string PatternRule::Label() const
{
    return "Files:";
}

std::string PatternRule::ButtonText() const
{
    return "Select";
}

int PatternRule::MaxLength() const
{
    return 255;
}

std::string PatternRule::Problem(const std::string &name) const
{
    return name.empty() ? std::string("Type a pattern, like *.xbe.") : std::string();
}

} // namespace fatxgui
