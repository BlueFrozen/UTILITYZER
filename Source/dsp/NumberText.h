#pragma once

#include <juce_core/juce_core.h>
#include <optional>

namespace ml
{
/** Reads a number the way people type it: "1.5", "1,5" (decimal comma), "-0,5 dB", a typographic
    minus, "44,100" or "1.000.000" (thousands separators), with units after it.
    Returns nothing when the text holds no number at all, so a control can keep its value instead
    of jumping to an extreme. allowThousands: a single comma followed by exactly three digits is a
    thousands separator ("44,100" = 44100); otherwise a comma is always the decimal separator, so
    "1,500" in a gain box is 1.5 dB. rest: receives the text after the number (units, "k"). */
inline std::optional<double> parseNumber (const juce::String& input, bool allowThousands = false, juce::String* rest = nullptr)
{
    juce::String t;
    for (auto c : input)
    {
        if (c == 0x2212 || c == 0x2012 || c == 0x2013 || c == 0x2014) // minus sign, dashes
            c = '-';
        if (c == ' ' || c == '\t' || c == 0x00a0 || c == 0x202f || c == '\'' || c == 0x2019) // spaces, 1'000
            continue;
        t += juce::String::charToString (c);
    }
    const int len = t.length();
    auto digitAt = [&t, len] (int i) { return i >= 0 && i < len && t[i] >= '0' && t[i] <= '9'; };
    int start = -1;
    for (int i = 0; i < len && start < 0; ++i)
        if (digitAt (i) || ((t[i] == '.' || t[i] == ',') && digitAt (i + 1)))
            start = i;
    if (start < 0)
        return std::nullopt;
    const bool negative = start > 0 && t[start - 1] == '-';
    int end = start;
    while (end < len && (digitAt (end) || t[end] == '.' || t[end] == ','))
        ++end;
    const auto token = t.substring (start, end).trimCharactersAtEnd (".,");
    if (rest != nullptr)
        *rest = t.substring (end);

    // "44,100" / "1.000.000": groups of exactly three digits after the first separator
    auto grouped = [&token] (juce::juce_wchar sep)
    {
        const auto parts = juce::StringArray::fromTokens (token, juce::String::charToString (sep), {});
        if (parts.size() < 2 || parts[0].isEmpty() || parts[0].length() > 3 || parts[0] == "0")
            return false;
        for (int i = 1; i < parts.size(); ++i)
            if (parts[i].length() != 3)
                return false;
        return true;
    };
    const int commas = token.length() - token.removeCharacters (",").length();
    const int dots = token.length() - token.removeCharacters (".").length();
    juce::String number = token;
    if (commas > 0 && dots > 0)
    {
        // both: the last one is the decimal separator ("1,234.5" or "1.234,5")
        const bool commaDecimal = token.lastIndexOfChar (',') > token.lastIndexOfChar ('.');
        number = token.removeCharacters (commaDecimal ? "." : ",").replaceCharacter (',', '.');
    }
    else if (commas + dots > 0)
    {
        const juce::juce_wchar sep = commas > 0 ? ',' : '.';
        if ((commas + dots > 1 || (allowThousands && sep == ',')) && grouped (sep))
            number = token.removeCharacters (juce::String::charToString (sep));
        else
        {
            // a decimal separator; a second one ends the number ("16.5.3" -> 16.5)
            const int first = token.indexOfChar (sep);
            const int second = token.indexOfChar (first + 1, sep);
            number = (second >= 0 ? token.substring (0, second) : token).replaceCharacter (sep, '.');
        }
    }
    const double v = number.getDoubleValue();
    return negative ? -v : v;
}

/** A typed frequency: "120", "1.5k", "1,5 kHz", "800 Hz", "44,100". fallback: the text holds no number. */
inline double parseHz (const juce::String& text, double fallback)
{
    juce::String rest;
    const auto v = parseNumber (text, true, &rest);
    if (! v.has_value())
        return fallback;
    return std::abs (*v) * (rest.startsWithIgnoreCase ("k") ? 1000.0 : 1.0);
}

/** A typed interval in semitones: "3", "-5 st", "2,5", "50 ct" or "-30 cents" (hundredths), "1 oct".
    Returns nothing when the text holds no number. */
inline std::optional<double> parseSemitones (const juce::String& text)
{
    juce::String rest;
    const auto v = parseNumber (text, false, &rest);
    if (! v.has_value())
        return std::nullopt;
    return *v * (rest.startsWithIgnoreCase ("c") ? 0.01 : rest.startsWithIgnoreCase ("o") ? 12.0 : 1.0);
}

/** "+3", "0", "-2.50", "+0.125": whole semitones without decimals, anything else to the cent or its tenth. */
inline juce::String semitonesToText (double semitones)
{
    const int tenths = juce::roundToInt (1000.0 * semitones), size = std::abs (tenths);
    const juce::String number = size % 1000 == 0 ? juce::String (size / 1000) : juce::String (size / 1000.0, size % 10 == 0 ? 2 : 3);
    return (tenths > 0 ? "+" : tenths < 0 ? "-" : "") + number;
}

/** A typed interval in cents: "20", "-7.5 ct", "0.2 st" (semitones), "1 oct". Nothing when the text holds no number. */
inline std::optional<double> parseCents (const juce::String& text)
{
    juce::String rest;
    const auto v = parseNumber (text, false, &rest);
    if (! v.has_value())
        return std::nullopt;
    return *v * (rest.startsWithIgnoreCase ("s") ? 100.0 : rest.startsWithIgnoreCase ("o") ? 1200.0 : 1.0);
}

/** "+20", "0", "-7.5" */
inline juce::String centsToText (double cents)
{
    const int tenths = juce::roundToInt (10.0 * cents), size = std::abs (tenths);
    return (tenths > 0 ? "+" : tenths < 0 ? "-" : "") + (size % 10 == 0 ? juce::String (size / 10) : juce::String (size / 10.0, 1));
}
} // namespace ml
