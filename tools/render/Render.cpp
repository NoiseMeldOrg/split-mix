// Renders a WAV file through Split Mix's sound engine, at the file's own sample rate.
//
// Usage: SplitMixRender <in.wav> <out.wav> [name=value ...]
// Names: clean amp room (levels 0 to 1), drive (dB), voice (0 to 5), cab (0 to 4),
//        tone (-1 to 1), stereo (0 or 1), match (0 or 1), roomvoice, size (0 to 1).
// Example: SplitMixRender sweep.wav out.wav clean=0 amp=1 room=0 cab=0 drive=24 match=0

#include "engine/BuiltInSounds.h"
#include "engine/Engine.h"

#include "NAM/dsp.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <iomanip>
#include <iostream>

int main (int argc, char* argv[])
{
    if (argc == 2 && juce::String (argv[1]) == "--dump-curves")
    {
        const auto& sounds = splitmix::BuiltInSounds::get();
        const auto* cab2x12 = sounds.cab (2);
        std::cout << std::fixed << std::setprecision (6);
        for (int v = 0; v < sounds.numAmpVoices(); ++v)
        {
            const auto& av = sounds.ampVoice (v);
            auto model = splitmix::BuiltInSounds::loadCapture (av.json, splitmix::BuiltInSounds::ampRate);
            const auto c = splitmix::measureCurve (
                splitmix::BuiltInSounds::captureRunner (*model, splitmix::BuiltInSounds::ampRate),
                splitmix::BuiltInSounds::captureMeasure (splitmix::BuiltInSounds::ampRate, &cab2x12->buffer));
            std::cout << "    // " << v << ": " << av.name << "\n";
            std::cout << "    { " << c.outputTrim << "f, " << c.silenceOffset << "f,\n      { ";
            for (size_t i = 0; i < c.curveDb.size(); ++i)
                std::cout << c.curveDb[i] << "f" << (i + 1 < c.curveDb.size() ? ", " : "");
            std::cout << " },\n      { ";
            for (size_t i = 0; i < c.curveCorrelation.size(); ++i)
                std::cout << c.curveCorrelation[i] << "f" << (i + 1 < c.curveCorrelation.size() ? ", " : "");
            std::cout << " } },\n";
        }
        return 0;
    }

    if (argc < 3)
    {
        std::cerr << "Usage: SplitMixRender <in.wav> <out.wav> [name=value ...]\n";
        return 2;
    }

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto inFile = cwd.getChildFile (argv[1]);
    const auto outFile = cwd.getChildFile (argv[2]);

    splitmix::EngineParams p;
    for (int a = 3; a < argc; ++a)
    {
        const juce::String arg (argv[a]);
        const auto name = arg.upToFirstOccurrenceOf ("=", false, false);
        const auto value = arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
        if      (name == "clean")     p.level[0] = value;
        else if (name == "amp")       p.level[1] = value;
        else if (name == "room")      p.level[2] = value;
        else if (name == "drive")     p.driveDb = value;
        else if (name == "voice")     p.ampVoice = (int) value;
        else if (name == "cab")       p.cab = (int) value;
        else if (name == "tone")      p.ampTone = value;
        else if (name == "stereo")    p.ampStereo = value > 0.5f;
        else if (name == "match")     p.levelMatch = value > 0.5f;
        else if (name == "roomvoice") p.roomVoice = (int) value;
        else if (name == "size")      p.roomSize = value;
        else { std::cerr << "Unknown setting: " << name << "\n"; return 2; }
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (inFile.createInputStream().release(), true));
    if (reader == nullptr)
    {
        std::cerr << "Cannot read " << inFile.getFullPathName() << "\n";
        return 1;
    }

    const auto n = (int) reader->lengthInSamples;
    const auto rate = reader->sampleRate;
    juce::AudioBuffer<float> in (2, n), out (2, n);
    reader->read (&in, 0, n, 0, true, true);
    if (reader->numChannels == 1)
        in.copyFrom (1, 0, in, 0, 0, n);

    splitmix::Engine engine;
    engine.prepare (rate, 2, 2, p);

    for (int pos = 0; pos < n; pos += 512)
    {
        const auto len = std::min (512, n - pos);
        const float* ins[] { in.getReadPointer (0, pos), in.getReadPointer (1, pos) };
        float* outs[] { out.getWritePointer (0, pos), out.getWritePointer (1, pos) };
        engine.process (ins, outs, {}, len, p);
    }

    // Remove the engine's own delay so the output lines up with the input.
    const auto latency = engine.getLatencySamples();
    juce::AudioBuffer<float> aligned (2, n);
    aligned.clear();
    for (int ch = 0; ch < 2; ++ch)
        aligned.copyFrom (ch, 0, out, ch, latency, n - latency);

    outFile.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (outFile.createOutputStream());
    const auto options = juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (2).withBitsPerSample (32)
                                                         .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    auto writer = wav.createWriterFor (stream, options);
    if (writer == nullptr)
    {
        std::cerr << "Cannot write " << outFile.getFullPathName() << "\n";
        return 1;
    }
    writer->writeFromAudioSampleBuffer (aligned, 0, n);
    std::cout << "Rendered " << n << " samples at " << rate << " Hz (delay " << latency << " samples removed)\n";
    return 0;
}
