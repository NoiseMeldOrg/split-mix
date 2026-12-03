#include "UserSounds.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include "NAM/dsp.h"
#include "json.hpp"

#include <cmath>

namespace splitmix::user
{
namespace
{
// The model types Split Mix plays. ConvNet and the Slimmable kinds take memory or a lock on
// every block (NAM issues #349 and #350), which the audio thread must never do.
bool playableArchitecture (const std::string& name) { return name == "WaveNet" || name == "LSTM" || name == "Linear"; }

bool isSlimmable (const nlohmann::json& file)
{
    const auto config = file.find ("config");
    if (config == file.end() || ! config->is_object())
        return false;
    const auto layers = config->find ("layers");
    if (layers == config->end() || ! layers->is_array())
        return false;
    // As NAM itself decides (wavenet/model.cpp): a "slimmable" object with a method. A null is not.
    for (const auto& layer : *layers)
        if (layer.is_object())
            if (const auto s = layer.find ("slimmable"); s != layer.end() && s->is_object() && ! s->value ("method", std::string()).empty())
                return true;
    return false;
}

// Reads a WAV or AIFF file from memory. Only those two: other formats need their license in
// THIRD_PARTY.md first (CMakeLists.txt).
std::unique_ptr<juce::AudioFormatReader> openAudio (const juce::MemoryBlock& file)
{
    juce::WavAudioFormat wav;
    juce::AiffAudioFormat aiff;
    for (juce::AudioFormat* format : { static_cast<juce::AudioFormat*> (&wav), static_cast<juce::AudioFormat*> (&aiff) })
    {
        auto stream = std::make_unique<juce::MemoryInputStream> (file, false);
        if (auto* reader = format->createReaderFor (stream.release(), true))
            return std::unique_ptr<juce::AudioFormatReader> (reader);
    }
    return nullptr;
}

double energy (const juce::AudioBuffer<float>& b, int channel)
{
    double e = 0;
    const auto* d = b.getReadPointer (channel);
    for (int i = 0; i < b.getNumSamples(); ++i)
        e += (double) d[i] * d[i];
    return e;
}
} // namespace

std::shared_ptr<const UserCapture> readCapture (const juce::MemoryBlock& file, const juce::String& name, juce::String& error)
{
    if (file.getSize() == 0 || file.getSize() > maxFileBytes)
    {
        error = file.getSize() == 0 ? "The file is empty." : "The file is too big to be an amp capture.";
        return nullptr;
    }

    try
    {
        const auto* text = static_cast<const char*> (file.getData());
        const auto parsed = nlohmann::json::parse (text, text + file.getSize(), nullptr, false);
        const auto arch = parsed.is_object() ? parsed.value ("architecture", std::string()) : std::string();
        if (arch.empty())
        {
            error = "This is not an amp capture (.nam) file.";
            return nullptr;
        }
        if (! playableArchitecture (arch) || isSlimmable (parsed))
        {
            error = "This capture is a " + juce::String (arch) + (isSlimmable (parsed) ? " (slimmable)" : "")
                  + " model. Split Mix plays WaveNet, LSTM and Linear captures, which run with no hiccups.";
            return nullptr;
        }

        auto model = BuiltInSounds::loadCapture (file, BuiltInSounds::ampRate);
        const auto rate = model->GetExpectedSampleRate() > 1000.0 ? model->GetExpectedSampleRate() : BuiltInSounds::ampRate;
        model->Reset (rate, BuiltInSounds::maxAmpBlock);

        auto capture = std::make_shared<UserCapture>();
        capture->name = name;
        capture->json = file;
        capture->rate = rate;
        capture->curve = measureCurve (BuiltInSounds::captureRunner (*model, rate),
                                       BuiltInSounds::captureMeasure (rate, &BuiltInSounds::get().cab (2)->buffer));

        for (auto v : capture->curve.curveDb)
            if (! std::isfinite (v))
            {
                error = "This capture makes no usable sound.";
                return nullptr;
            }
        if (! std::isfinite (capture->curve.outputTrim) || capture->curve.outputTrim <= 0.0f)
        {
            error = "This capture makes no usable sound.";
            return nullptr;
        }
        return capture;
    }
    catch (const std::exception& e)
    {
        error = "This capture cannot be read (" + juce::String (e.what()).upToFirstOccurrenceOf ("\n", false, false) + ").";
        return nullptr;
    }
}

std::shared_ptr<const UserImpulse> readImpulse (const juce::MemoryBlock& file, const juce::String& name, bool room, juce::String& error)
{
    if (file.getSize() == 0 || file.getSize() > maxFileBytes)
    {
        error = file.getSize() == 0 ? "The file is empty." : "The file is too big.";
        return nullptr;
    }

    // The header is checked before any memory is taken for the sound: a broken file cannot ask
    // for gigabytes (review finding 5).
    auto reader = openAudio (file);
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate < 8000.0 || reader->sampleRate > 768000.0
        || reader->numChannels == 0 || reader->numChannels > 8)
    {
        error = "This is not a WAV or AIFF sound file Split Mix can read.";
        return nullptr;
    }

    const auto rate = reader->sampleRate;
    const auto maxLength = (juce::int64) (rate * (room ? maxRoomSeconds : maxCabSeconds));
    const auto length = (int) juce::jmin (reader->lengthInSamples, maxLength);
    const auto channels = room ? juce::jmin (2, (int) reader->numChannels) : 1;

    // Only the one or two channels used are read: the first two of a room, the first of a cab.
    juce::AudioBuffer<float> buffer (channels, length);
    reader->read (&buffer, 0, length, 0, true, channels > 1);

    // A response that was cut short fades out, so it does not end with a click.
    if (reader->lengthInSamples > maxLength)
    {
        const auto fade = juce::jmin (length / 4, (int) (0.05 * rate));
        for (int ch = 0; ch < channels; ++ch)
            buffer.applyGainRamp (ch, length - fade, fade, 1.0f, 0.0f);
    }

    double total = 0;
    for (int ch = 0; ch < channels; ++ch)
        total += energy (buffer, ch);
    if (! std::isfinite (total) || total < 1.0e-12)
    {
        error = "This sound file is silent.";
        return nullptr;
    }

    auto impulse = std::make_shared<UserImpulse>();
    impulse->name = name;
    impulse->file = file;
    impulse->ir.name = name;
    impulse->ir.sampleRate = rate;

    if (room)
    {
        impulse->ir.rt60Seconds = measureRingSeconds (buffer, rate);
    }
    else
    {
        // The built-in cabinets are loaded as they are (no normalising). A cab file gets the
        // same energy as the built-in 2x12, so a change of cabinet does not jump in level.
        const auto& ref = BuiltInSounds::get().cab (2)->buffer;
        buffer.applyGain ((float) std::sqrt (energy (ref, 0) / total));
    }

    impulse->ir.buffer = std::move (buffer);
    return impulse;
}

float measureRingSeconds (const juce::AudioBuffer<float>& b, double rate)
{
    // Schroeder's backward integration: the energy still to come, in dB, falls in a line whose
    // slope gives the ring time. Fitted between -5 and -25 dB (T20), or as far as it goes.
    const auto n = b.getNumSamples();
    if (n < 16)
        return 0.05f;

    std::vector<double> edc ((size_t) n);
    double sum = 0;
    for (int i = n; --i >= 0;)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            sum += (double) b.getSample (ch, i) * b.getSample (ch, i);
        edc[(size_t) i] = sum;
    }
    if (sum <= 0.0)
        return 0.05f;

    const auto dbAt = [&] (int i) { return 10.0 * std::log10 (edc[(size_t) i] / sum + 1.0e-30); };
    int start = -1, end = -1;
    for (int i = 0; i < n; ++i)
    {
        const auto db = dbAt (i);
        if (start < 0 && db <= -5.0) start = i;
        if (db <= -25.0) { end = i; break; }
    }
    if (start < 0)
        return 0.05f;
    if (end < 0)
        end = n - 1;
    const auto drop = dbAt (start) - dbAt (end);
    if (end <= start || drop < 1.0)
        return (float) juce::jlimit (0.05, 20.0, (double) n / rate);

    const auto seconds = (double) (end - start) / rate;
    return (float) juce::jlimit (0.05, 20.0, 60.0 * seconds / drop);
}
} // namespace splitmix::user
