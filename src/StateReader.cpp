#include "StateReader.h"

#include <cmath>

namespace splitmix
{
bool parseStateNumber (const juce::String& raw, double& result)
{
    const auto text = raw.trim();
    if (text.isEmpty() || text.length() > 40)
        return false;

    // [sign] digits [mark digits] [e [sign] digits], with one mark, a point or a comma.
    int i = 0;
    const auto n = text.length();
    const auto isDigit = [&] (int at) { return at < n && juce::CharacterFunctions::isDigit (text[at]); };

    if (text[i] == '+' || text[i] == '-') ++i;
    int digits = 0;
    while (isDigit (i)) { ++i; ++digits; }
    if (i < n && (text[i] == '.' || text[i] == ','))
    {
        ++i;
        while (isDigit (i)) { ++i; ++digits; }
    }
    if (digits == 0)
        return false;
    if (i < n && (text[i] == 'e' || text[i] == 'E'))
    {
        ++i;
        if (i < n && (text[i] == '+' || text[i] == '-')) ++i;
        if (! isDigit (i))
            return false;
        while (isDigit (i)) ++i;
    }
    if (i != n)
        return false;

    const auto value = text.replaceCharacter (',', '.').getDoubleValue();
    if (! std::isfinite (value))
        return false;

    result = value;
    return true;
}

void cleanStateNumbers (juce::ValueTree& state)
{
    static const juce::Identifier paramTag { "PARAM" };
    static const juce::Identifier valueKey { "value" };

    for (auto child : state)
    {
        if (! child.hasType (paramTag) || ! child.hasProperty (valueKey))
            continue;

        const auto& v = child.getProperty (valueKey);
        if (! v.isString())
            continue;

        double number = 0;
        if (parseStateNumber (v.toString(), number))
            child.setProperty (valueKey, number, nullptr);
        else
            child.removeProperty (valueKey, nullptr);
    }
}
} // namespace splitmix
