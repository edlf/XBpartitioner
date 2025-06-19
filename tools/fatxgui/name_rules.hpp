#ifndef FATXGUI_NAME_RULES_HPP_
#define FATXGUI_NAME_RULES_HPP_

// The names the browser asks for: what each is for, and what's wrong with one

#include <string>

namespace fatxgui
{

// What a name is asked for, and what's wrong with it
class NameRule
{
  public:
    virtual ~NameRule() = default;
    virtual std::string Title() const = 0;
    virtual std::string Label() const = 0;
    virtual std::string ButtonText() const = 0;
    virtual int MaxLength() const = 0;
    // Empty if the name may be used
    virtual std::string Problem(const std::string &name) const = 0;
};

class FolderNameRule : public NameRule
{
  public:
    std::string Title() const override;
    std::string Label() const override;
    std::string ButtonText() const override;
    int MaxLength() const override;
    std::string Problem(const std::string &name) const override;
};

class VolumeLabelRule : public NameRule
{
  public:
    std::string Title() const override;
    std::string Label() const override;
    std::string ButtonText() const override;
    int MaxLength() const override;
    std::string Problem(const std::string &name) const override;
};

// A partition's file or folder: the same names as a new folder's
class FatxRenameRule : public FolderNameRule
{
  public:
    std::string Title() const override;
    std::string ButtonText() const override;
};

// A file or folder on the PC
class PcNameRule : public NameRule
{
  public:
    // A rename, or a new folder
    PcNameRule(const char *title, const char *button) : m_title(title), m_button(button)
    {
    }
    std::string Title() const override;
    std::string Label() const override;
    std::string ButtonText() const override;
    int MaxLength() const override;
    std::string Problem(const std::string &name) const override;

  private:
    const char *const m_title;
    const char *const m_button;
};

// Which names to select, with * and ?
class PatternRule : public NameRule
{
  public:
    std::string Title() const override;
    std::string Label() const override;
    std::string ButtonText() const override;
    int MaxLength() const override;
    std::string Problem(const std::string &name) const override;
};

} // namespace fatxgui

#endif // FATXGUI_NAME_RULES_HPP_
