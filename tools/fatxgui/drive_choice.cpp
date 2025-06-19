// See drive_choice.hpp

#include "drive_choice.hpp"

#include "platform.hpp"
#include "text.hpp"

namespace fatxgui
{

std::string DriveChoice::Refusal(const DriveInfo &) const
{
    return std::string();
}

bool DriveChoice::AsksLayout() const
{
    return false;
}

void DriveChoice::SetLayout(int layout, bool lba48_v4)
{
    m_layout = layout;
    m_lba48_v4 = lba48_v4;
}

std::string OpenDriveChoice::Title() const
{
    return "Open a drive";
}

std::string OpenDriveChoice::Intro() const
{
    return "Drives with an Xbox partition table or a FATX volume (like a memory unit), connected directly or by USB. "
           "Changes are written straight to the drive, so back it up first. Some USB adapters don't pass TRIM on.";
}

std::string OpenDriveChoice::ButtonText() const
{
    return "Open";
}

bool OpenDriveChoice::Lists(const DriveInfo &drive) const
{
    return drive.content != DRIVE_OTHER;
}

std::string OpenDriveChoice::Holds(const DriveInfo &drive) const
{
    return drive.content == DRIVE_XBOX_TABLE ? format("%d partitions", drive.partitions) : std::string("FATX, no partition table");
}

void OpenDriveChoice::Choose(Commands &commands, const DriveInfo &drive) const
{
    commands.OpenDrive(drive.number);
}

std::string FormatFatxChoice::Title() const
{
    return "Format a drive as FATX";
}

std::string FormatFatxChoice::Intro() const
{
    return std::string("Makes a whole drive one FATX volume with no partition table, the layout of a memory unit. "
                       "Everything on it is erased, FATX already on it included. Only removable USB drives up to 4 GB, "
                       "with no volume ") +
           SYSTEM_NAME + " has mounted.";
}

std::string FormatFatxChoice::ButtonText() const
{
    return "Format...";
}

bool FormatFatxChoice::Lists(const DriveInfo &drive) const
{
    return drive.content != DRIVE_XBOX_TABLE;
}

std::string FormatFatxChoice::Holds(const DriveInfo &drive) const
{
    if (drive.content == DRIVE_FATX)
    {
        return "FATX";
    }
    return drive.mounted_volumes.empty() ? std::string() : "mounted: " + drive.mounted_volumes;
}

std::string FormatFatxChoice::Refusal(const DriveInfo &drive) const
{
    return format_refusal(drive);
}

void FormatFatxChoice::Choose(Commands &commands, const DriveInfo &drive) const
{
    commands.AskFormatDrive(drive);
}

std::string FormatXboxChoice::Title() const
{
    return "Format a drive as an Xbox hard drive";
}

std::string FormatXboxChoice::Intro() const
{
    return std::string("Writes an Xbox partition table and formats every partition with FATX, like XBpartitioner. "
                       "Everything on the drive is erased. Drives with a volume ") +
           SYSTEM_NAME +
           " has mounted are never formatted here. "
           "C is left empty: put a dashboard on it before the Xbox can boot from the drive.";
}

std::string FormatXboxChoice::ButtonText() const
{
    return "Format...";
}

bool FormatXboxChoice::Lists(const DriveInfo &) const
{
    return true;
}

std::string FormatXboxChoice::Holds(const DriveInfo &drive) const
{
    std::string holds = drive.content == DRIVE_XBOX_TABLE ? "Xbox partitions" : (drive.content == DRIVE_FATX ? "FATX" : "");
    if (!drive.mounted_volumes.empty())
    {
        holds += (holds.empty() ? "mounted: " : ", mounted: ") + drive.mounted_volumes;
    }
    return holds;
}

std::string FormatXboxChoice::Refusal(const DriveInfo &drive) const
{
    return xbox_format_refusal(drive);
}

bool FormatXboxChoice::AsksLayout() const
{
    return true;
}

void FormatXboxChoice::Choose(Commands &commands, const DriveInfo &drive) const
{
    const XboxHddSpec spec = {(XboxHddLayout)m_layout, m_lba48_v4, (uint32_t)(current_time() / 10000 * 2654435761u)};
    commands.AskFormatXboxHdd(drive, spec);
}

} // namespace fatxgui
