#include "drive_selection.h"
#include <ctype.h>
#include <string.h>

// Reads a path from left to right. Every step fails past the end.
class PathReader
{
  public:
    PathReader(const char *path, size_t length) : m_path(path), m_length(path != NULL ? length : 0), m_position(0)
    {
    }

    // Skips text, in any case. False, without moving, if something else is there.
    bool Skip(const char *text)
    {
        const size_t text_length = strlen(text);
        if (m_length - m_position < text_length)
        {
            return false;
        }
        for (size_t i = 0; i < text_length; i++)
        {
            if (tolower((unsigned char)m_path[m_position + i]) != tolower((unsigned char)text[i]))
            {
                return false;
            }
        }
        m_position += text_length;
        return true;
    }

    // The number here, or -1 if there is none or it's above limit
    int ReadNumber(int limit)
    {
        int number = -1;
        while (m_position < m_length && isdigit((unsigned char)m_path[m_position]))
        {
            number = (number < 0 ? 0 : number * 10) + (m_path[m_position] - '0');
            if (number > limit)
            {
                return -1;
            }
            m_position++;
        }
        return number;
    }

    bool AtEnd() const
    {
        return m_position == m_length;
    }

  private:
    const char *const m_path;
    const size_t m_length;
    size_t m_position;
};

LaunchLocation ParseLaunchPath(const char *path, size_t length)
{
    const LaunchLocation unknown = {HARD_DRIVE_PRIMARY, -1};
    PathReader reader(path, length);
    if (!reader.Skip("\\Device\\Harddisk"))
    {
        return unknown;
    }
    const int drive = reader.ReadNumber(HARD_DRIVE_COUNT - 1);
    if (drive < 0 || !reader.Skip("\\Partition"))
    {
        return unknown;
    }
    const int number = reader.ReadNumber((int)XboxPartitionTableEntryCount);
    if (number < 1 || (!reader.AtEnd() && !reader.Skip("\\")))
    {
        return unknown;
    }
    const LaunchLocation location = {(HardDrive)drive, number - 1};
    return location;
}
