#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Font helper that compiles on JUCE 7 (used for the MinGW Windows build) and JUCE 8
inline juce::Font xfont (float size, bool bold = false)
{
   #if JUCE_MAJOR_VERSION >= 8
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (size, bold ? juce::Font::bold : juce::Font::plain);
   #endif
}

namespace XC
{
    const juce::Colour bg       { 0xff0d0e18 };
    const juce::Colour panel    { 0xff161a2b };
    const juce::Colour panelHi  { 0xff1f2440 };
    const juce::Colour teal     { 0xff3ef2d0 };
    const juce::Colour magenta  { 0xffff4fa3 };
    const juce::Colour violet   { 0xff8a7dff };
    const juce::Colour text     { 0xffd2d6f0 };
    const juce::Colour dim      { 0xff6b7094 };
}

