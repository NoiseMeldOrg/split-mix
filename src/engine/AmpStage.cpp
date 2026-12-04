#include "AmpStage.h"
#include "BuiltInSounds.h"
#include "FilterMap.h"

#include "NAM/dsp.h"

#include <cmath>

namespace splitmix
{
namespace
{
constexpr double rampSeconds = 0.03;

bool builtInCab (int choice) noexcept { return choice >= 1 && choice <= 3; }
} // namespace

AmpStage::BuiltInVoice::BuiltInVoice() = default;
AmpStage::BuiltInVoice::~BuiltInVoice() = default;

AmpStage::UserVoice::UserVoice() = default;
AmpStage::UserVoice::~UserVoice() = default;

AmpStage::AmpStage() = default;
AmpStage::~AmpStage() = default;

std::unique_ptr<AmpStage::BuiltInVoice> AmpStage::makeBuiltInVoice (int choice) const
{
    const auto& sounds = BuiltInSounds::get();
    const auto idx = sounds.clampAmpChoice (choice);
    auto voice = std::make_unique<BuiltInVoice>();
    voice->voiceIndex = idx;
    for (size_t ch = 0; ch < 2; ++ch)
        voice->models[ch] = sounds.makeAmp (idx);
    return voice;
}

std::unique_ptr<AmpStage::UserVoice> AmpStage::makeUserVoice (std::shared_ptr<const UserCapture> capture) const
{
    if (capture == nullptr || hostRate <= 0.0)
        return nullptr;

    auto voice = std::make_unique<UserVoice>();
    voice->capture = capture;
    const bool needsResampling = std::abs (hostRate - capture->rate) > 0.5;

    try
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            voice->models[ch] = BuiltInSounds::loadCapture (capture->json, capture->rate);
            auto* model = voice->models[ch].get();
            voice->callbacks[ch] = [model] (float* in, float* out, int n)
            {
                for (int pos = 0; pos < n; pos += BuiltInSounds::maxAmpBlock)
                {
                    const auto len = std::min (BuiltInSounds::maxAmpBlock, n - pos);
                    float* ip = in + pos;
                    float* op = out + pos;
                    model->process (&ip, &op, len);
                }
            };

            if (needsResampling)
            {
                voice->resamplers[ch] = std::make_unique<Resampler> (capture->rate);
                voice->resamplers[ch]->prepare (hostRate, maxBlockSize);
                voice->latency = voice->resamplers[ch]->getLatency();
            }
        }
    }
    catch (const std::exception&)
    {
        return nullptr;   // the file was checked when it loaded, so this should not happen
    }
    return voice;
}

void AmpStage::prepare (double rate, int maxBlock, const EngineParams& params,
                        const BuiltInSounds::Ir* cabIr, std::shared_ptr<const UserCapture> capture)
{
    const auto& sounds = BuiltInSounds::get();
    const bool rateChanged = std::abs (rate - hostRate) > 0.01 || maxBlock != maxBlockSize;
    hostRate = rate;
    maxBlockSize = maxBlock;

    // Load only the currently selected built-in voice (reusing it when unchanged so CLAP restarts stay instant).
    const auto wantedVoice = sounds.clampAmpChoice (params.ampVoice);
    builtInBox.item.reset();
    builtInBox.state.store (dsp::SwapBox<std::unique_ptr<BuiltInVoice>>::empty, std::memory_order_release);
    if (builtInActive == nullptr || builtInActive->voiceIndex != wantedVoice)
        builtInActive = makeBuiltInVoice (wantedVoice);

    if (rateChanged || captureCallbacks[0] == nullptr)
    {
        const bool needsResampling = std::abs (hostRate - BuiltInSounds::ampRate) > 0.5;
        builtInLatency = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            captureCallbacks[(size_t) ch] = [this, ch] (float* in, float* out, int n) { runCapture (ch, in, out, n); };

            if (needsResampling)
            {
                auto r = std::make_unique<Resampler> (BuiltInSounds::ampRate);
                r->prepare (hostRate, maxBlock);
                builtInLatency = r->getLatency();
                resamplers[(size_t) ch] = std::move (r);
            }
            else
            {
                resamplers[(size_t) ch].reset();
            }
        }
        scratch.assign ((size_t) maxBlock, 0.0f);
        zeroBuf.assign ((size_t) BuiltInSounds::maxAmpBlock, 0.0f);
    }
    dcR = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 5.0 / juce::jmax (1000.0, hostRate));

    // The capture file, made for this rate. Nothing may be half handed over across a prepare.
    userBox.item.reset();
    userBox.state.store (dsp::SwapBox<std::unique_ptr<UserVoice>>::empty, std::memory_order_release);
    userActive = makeUserVoice (capture);
    curveBox.state.store (dsp::SwapBox<AmpCurve>::empty, std::memory_order_release);

    const juce::dsp::ProcessSpec spec { hostRate, (juce::uint32) maxBlock, 2 };
    lowCut.prepare (hostRate, 2, dsp::CutFilter::Type::lowCut);
    highCut.prepare (hostRate, 2, dsp::CutFilter::Type::highCut);

    drive.reset (hostRate, rampSeconds);
    drive.setCurrentAndTargetValue (dsp::dbToGain (params.driveDb));

    tone.prepare (hostRate);

    // Load the cabinet before prepare, so it is active on the first block.
    if (cabIr != nullptr)
    {
        juce::AudioBuffer<float> copy (cabIr->buffer);
        cab.loadImpulseResponse (std::move (copy), cabIr->sampleRate, juce::dsp::Convolution::Stereo::no,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    }
    cabOn = cabIr != nullptr;
    cab.prepare (spec);

    switchGain.reset (hostRate, rampSeconds / 2);
    switchGain.setCurrentAndTargetValue (1.0f);
    activeSource = params.ampSource;
    activeVoice = wantedVoice;
    activeStereo = params.ampStereo;
    activeTrim = activeSource == Source::builtIn ? sounds.ampVoice (activeVoice).outputTrim
               : activeSource == Source::file && userActive != nullptr ? userActive->capture->curve.outputTrim
               : 1.0f;
    activeSilenceOffset = activeCurve().silenceOffset;
    dcPrevX = { activeSilenceOffset * activeTrim, activeSilenceOffset * activeTrim };
    dcPrevY = {};
}

void AmpStage::runCapture (int channel, float* in, float* out, int n) noexcept
{
    if (builtInActive == nullptr || builtInActive->models[(size_t) channel] == nullptr)
    {
        std::fill (out, out + n, 0.0f);
        return;
    }
    auto& model = *builtInActive->models[(size_t) channel];

    for (int pos = 0; pos < n; pos += BuiltInSounds::maxAmpBlock)
    {
        const auto len = std::min (BuiltInSounds::maxAmpBlock, n - pos);
        float* ip = in + pos;
        float* op = out + pos;
        model.process (&ip, &op, len);
    }
}

void AmpStage::takeNewCab() noexcept
{
    if (cabBox.state.load (std::memory_order_acquire) != dsp::IrMailbox::ready)
        return;

    if (cabBox.buffer.getNumSamples() > 0)
    {
        cab.loadImpulseResponse (std::move (cabBox.buffer), cabBox.sampleRate, juce::dsp::Convolution::Stereo::no,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        ++swaps;
    }

    cabBox.state.store (dsp::IrMailbox::free, std::memory_order_release);
}

int AmpStage::getLatencySamples (const EngineParams& params) const noexcept
{
    switch (activeSource)
    {
        case Source::builtIn: return builtInLatency;
        case Source::file:    return userActive != nullptr ? userActive->latency : 0;
        case Source::plugin:  return juce::jmax (0, params.ampPluginLatency);
        case Source::nothing: break;
    }
    return 0;
}

int AmpStage::getCaptureLatencyForRate (double captureRate) const
{
    if (hostRate <= 0.0 || captureRate <= 0.0 || std::abs (hostRate - captureRate) <= 0.5)
        return 0;
    Resampler r (captureRate);
    r.prepare (hostRate, maxBlockSize > 0 ? maxBlockSize : 1024);
    return r.getLatency();
}

void AmpStage::clearAudioState() noexcept
{
    lowCut.reset();
    highCut.reset();
    tone.reset();
    cab.reset();
    for (auto& r : resamplers)
        if (r != nullptr)
            r->reset();
    if (userActive != nullptr)
        for (auto& r : userActive->resamplers)
            if (r != nullptr)
                r->reset();

    // Flush the active neural model's dilation ring buffer with zeros (no allocation) and seed
    // the DC blocker to the model's resting output so sample 0 after reset() is exact silence.
    const int flushChunks = 8; // 8 * 256 = 2048 samples (> WaveNet receptive field)
    if (! zeroBuf.empty() && scratch.size() >= (size_t) BuiltInSounds::maxAmpBlock)
    {
        const int chunk = BuiltInSounds::maxAmpBlock;
        if (activeSource == Source::builtIn && builtInActive != nullptr)
        {
            for (size_t ch = 0; ch < 2; ++ch)
                if (builtInActive->models[ch] != nullptr)
                {
                    for (int k = 0; k < flushChunks; ++k)
                    {
                        float* ip = zeroBuf.data();
                        float* op = scratch.data();
                        builtInActive->models[ch]->process (&ip, &op, chunk);
                    }
                    dcPrevX[ch] = scratch[(size_t) (chunk - 1)] * activeTrim;
                    dcPrevY[ch] = 0.0f;
                }
            return;
        }
        if (activeSource == Source::file && userActive != nullptr)
        {
            for (size_t ch = 0; ch < 2; ++ch)
                if (userActive->models[ch] != nullptr)
                {
                    for (int k = 0; k < flushChunks; ++k)
                    {
                        float* ip = zeroBuf.data();
                        float* op = scratch.data();
                        userActive->models[ch]->process (&ip, &op, chunk);
                    }
                    dcPrevX[ch] = scratch[(size_t) (chunk - 1)] * activeTrim;
                    dcPrevY[ch] = 0.0f;
                }
            return;
        }
    }
    dcPrevX = { activeSilenceOffset * activeTrim, activeSilenceOffset * activeTrim };
    dcPrevY = {};
}

const AmpCurve& AmpStage::activeCurve() const noexcept
{
    static const AmpCurve flat;
    switch (activeSource)
    {
        case Source::builtIn: return BuiltInSounds::get().ampVoice (activeVoice);
        case Source::file:    return userActive != nullptr ? userActive->capture->curve : flat;
        case Source::plugin:  return pluginCurve;
        case Source::nothing: break;
    }
    return flat;
}

float AmpStage::activeInputScaleDb() const noexcept
{
    static const auto captureDb = juce::Decibels::gainToDecibels (BuiltInSounds::modelInputScale);
    return activeSource == Source::plugin ? 0.0f : captureDb;
}

void AmpStage::switchNow (const EngineParams& params) noexcept
{
    const auto& sounds = BuiltInSounds::get();
    activeSource = params.ampSource;
    if (builtInBox.take (builtInActive) && builtInActive != nullptr)
        activeVoice = builtInActive->voiceIndex;
    activeStereo = params.ampStereo;
    userBox.take (userActive);
    ++swaps;

    activeTrim = activeSource == Source::builtIn ? sounds.ampVoice (activeVoice).outputTrim
               : activeSource == Source::file && userActive != nullptr ? userActive->capture->curve.outputTrim
               : 1.0f;
    activeSilenceOffset = activeCurve().silenceOffset;
    dcPrevX = { activeSilenceOffset * activeTrim, activeSilenceOffset * activeTrim };
    dcPrevY = {};
}

void AmpStage::process (juce::AudioBuffer<float>& io, int n, const EngineParams& params, int offset) noexcept
{
    // The measured curve of the user's plugin is not heard, so it is taken at once.
    if (curveBox.take (pluginCurve))
        ++swaps;   // the amp's expected gain is another now

    // A new capture file waiting while no capture file plays is not heard either: taken at once.
    if (activeSource != Source::file && params.ampSource != Source::file)
        userBox.take (userActive);

    // A new built-in voice waiting while no built-in voice plays is taken at once.
    if (activeSource != Source::builtIn && params.ampSource != Source::builtIn)
        if (builtInBox.take (builtInActive) && builtInActive != nullptr)
            activeVoice = builtInActive->voiceIndex;

    // A change of voice, source, capture file, or mono and stereo dips to zero first, then switches.
    const bool wantsSwitch = params.ampSource != activeSource
                          || (params.ampSource == Source::builtIn && builtInBox.isReady())
                          || params.ampStereo != activeStereo
                          || userBox.isReady();
    if (wantsSwitch && ! switchGain.isSmoothing() && switchGain.getCurrentValue() <= 0.0f)
        switchNow (params);
    switchGain.setTargetValue (wantsSwitch ? 0.0f : 1.0f);

    auto* left = io.getWritePointer (0);
    auto* right = io.getWritePointer (1);

    // Mono amp: one capture (or the plugin, fed in mono) hears both sides.
    if (! activeStereo)
        for (int i = 0; i < n; ++i)
            left[i] = 0.5f * (left[i] + right[i]);

    const int channels = activeStereo ? 2 : 1;

    // The Filter turned up: a low cut before the amp, so the amp stays tight.
    lowCut.process (io, channels, n, filter::lowCutHz (params.ampFilter), filter::side (params.ampFilter) > 0);

    // Drive. Into a capture, Drive 0 is -24 dB (the level the captures are trained for); into the
    // user's plugin, Drive 0 changes nothing.
    const auto scale = activeSource == Source::plugin ? 1.0f : BuiltInSounds::modelInputScale;
    drive.setTargetValue (dsp::dbToGain (params.driveDb));
    for (int i = 0; i < n; ++i)
    {
        const auto g = drive.getNextValue() * scale;
        for (int ch = 0; ch < channels; ++ch)
            io.getWritePointer (ch)[i] *= g;
    }

    // The amp.
    if (activeSource == Source::builtIn || (activeSource == Source::file && userActive != nullptr))
    {
        const bool user = activeSource == Source::file;
        for (int ch = 0; ch < channels; ++ch)
        {
            float* data = io.getWritePointer (ch);
            float* out = scratch.data();
            auto& r = user ? userActive->resamplers[(size_t) ch] : resamplers[(size_t) ch];
            auto& callback = user ? userActive->callbacks[(size_t) ch] : captureCallbacks[(size_t) ch];

            if (r != nullptr)
                r->process (data, out, n, callback);
            else
                callback (data, out, n);

            auto px = dcPrevX[(size_t) ch];
            auto py = dcPrevY[(size_t) ch];
            for (int i = 0; i < n; ++i)
            {
                const auto x = out[i] * activeTrim;
                const auto y = x - px + dcR * py;
                px = x;
                py = y;
                data[i] = y;
            }
            dcPrevX[(size_t) ch] = px;
            dcPrevY[(size_t) ch] = py;
        }
    }
    else if (activeSource == Source::plugin && external != nullptr)
    {
        external->process (io, n, ! activeStereo, offset);   // silent when no plugin is ready
    }
    else
    {
        io.clear (0, n);
    }

    if (! activeStereo)
        io.copyFrom (1, 0, io, 0, 0, n);

    for (int i = 0; i < n; ++i)
    {
        const auto g = switchGain.getNextValue();
        left[i] *= g;
        right[i] *= g;
    }

    tone.process (io, 2, n, params.ampTone);

    takeNewCab();
    cabOn = builtInCab (params.cab) || (params.cab == 4 && params.cabFileLoaded);

    juce::dsp::AudioBlock<float> block (io.getArrayOfWritePointers(), 2, (size_t) n);
    juce::dsp::ProcessContextReplacing<float> context (block);
    context.isBypassed = ! cabOn;
    cab.process (context);

    // The Filter turned down: a high cut after the amp and its cabinet.
    highCut.process (io, 2, n, filter::highCutHz (params.ampFilter), filter::side (params.ampFilter) < 0);
}
} // namespace splitmix
