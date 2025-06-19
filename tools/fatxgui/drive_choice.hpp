#ifndef FATXGUI_DRIVE_CHOICE_HPP_
#define FATXGUI_DRIVE_CHOICE_HPP_

// What a drive is picked for: to open it, or to format it as FATX or as an
// Xbox hard drive. The drive dialog lists the drives the choice takes.

#include <string>

#include "commands.hpp"

namespace fatxgui
{

// What the drive dialog is picking a drive for
class DriveChoice
{
  public:
    virtual ~DriveChoice() = default;
    virtual std::string Title() const = 0;
    virtual std::string Intro() const = 0;
    virtual std::string ButtonText() const = 0;
    // Whether the drive is in the list
    virtual bool Lists(const DriveInfo &drive) const = 0;
    // What's on it, for the list
    virtual std::string Holds(const DriveInfo &drive) const = 0;
    // Why it can't be picked; empty if it can
    virtual std::string Refusal(const DriveInfo &drive) const;
    // Whether the Xbox layout and table version are asked for
    virtual bool AsksLayout() const;
    virtual void Choose(Commands &commands, const DriveInfo &drive) const = 0;

    void SetLayout(int layout, bool lba48_v4);

  protected:
    int m_layout = XBOX_HDD_F; // XboxHddLayout
    bool m_lba48_v4 = true;
};

class OpenDriveChoice : public DriveChoice
{
  public:
    std::string Title() const override;
    std::string Intro() const override;
    std::string ButtonText() const override;
    bool Lists(const DriveInfo &drive) const override;
    std::string Holds(const DriveInfo &drive) const override;
    void Choose(Commands &commands, const DriveInfo &drive) const override;
};

// Every drive but Xbox hard drives (those have their own), FATX sticks included
class FormatFatxChoice : public DriveChoice
{
  public:
    std::string Title() const override;
    std::string Intro() const override;
    std::string ButtonText() const override;
    bool Lists(const DriveInfo &drive) const override;
    std::string Holds(const DriveInfo &drive) const override;
    std::string Refusal(const DriveInfo &drive) const override;
    void Choose(Commands &commands, const DriveInfo &drive) const override;
};

class FormatXboxChoice : public DriveChoice
{
  public:
    std::string Title() const override;
    std::string Intro() const override;
    std::string ButtonText() const override;
    bool Lists(const DriveInfo &drive) const override;
    std::string Holds(const DriveInfo &drive) const override;
    std::string Refusal(const DriveInfo &drive) const override;
    bool AsksLayout() const override;
    void Choose(Commands &commands, const DriveInfo &drive) const override;
};

} // namespace fatxgui

#endif // FATXGUI_DRIVE_CHOICE_HPP_
