#ifndef FATXGUI_QT_UTIL_HPP_
#define FATXGUI_QT_UTIL_HPP_

// What the Qt windows share: UTF-8 text, the tones' colors, paths

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QString>
#include <QWidget>

#include <filesystem>
#include <string>
#include <vector>

#include "tone.hpp"

namespace fatxgui
{

extern const char APP_TITLE[];

inline QString qstr(const std::string &text)
{
    return QString::fromUtf8(text.data(), (int)text.size());
}

inline std::string ustr(const QString &text)
{
    return text.toUtf8().toStdString();
}

inline std::filesystem::path qpath(const QString &text)
{
    return std::filesystem::path(text.toUtf8().toStdString());
}

inline QString qpath_text(const std::filesystem::path &path)
{
    return QString::fromStdString(path.string());
}

// One line each
inline QString joined(const std::vector<std::string> &lines)
{
    QString text;
    for (const std::string &line : lines)
    {
        text += (text.isEmpty() ? QString() : QString("\n")) + qstr(line);
    }
    return text;
}

// Readable on the palette's window color, light or dark
inline QColor tone_color(Tone tone, const QPalette &palette)
{
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    switch (tone)
    {
    case TONE_DIM:
        return palette.color(QPalette::Disabled, QPalette::WindowText);
    case TONE_GOOD:
        return dark ? QColor(110, 200, 110) : QColor(16, 124, 16);
    case TONE_WARN:
        return dark ? QColor(235, 175, 70) : QColor(157, 93, 0);
    case TONE_ERROR:
        return dark ? QColor(255, 120, 105) : QColor(196, 43, 28);
    default:
        return palette.color(QPalette::WindowText);
    }
}

// A label's text in a tone
inline void set_tone(QWidget *widget, Tone tone)
{
    QPalette palette = widget->palette();
    palette.setColor(QPalette::WindowText, tone_color(tone, QApplication::palette(widget)));
    widget->setPalette(palette);
}

} // namespace fatxgui

#endif // FATXGUI_QT_UTIL_HPP_
