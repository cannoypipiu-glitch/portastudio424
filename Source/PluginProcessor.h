#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class GranularPitchShifter
{
public:
    void prepare(double sampleRate)
    {
        sr = sampleRate;
        bufferSize = static_cast<int>(sr * 0.1);
        buffer.assign(bufferSize, 0.0f);
        writePos = 0;
        phase = 0.0f;
    }

    void reset()
    {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        phase = 0.0f;
    }

    float processSample(float input, float semitones)
    {
        if (std::abs(semitones) < 0.01f || bufferSize == 0)
            return input;

        buffer[writePos] = input;

        float ratio = std::pow(2.0f, semitones / 12.0f);
        float windowSize = static_cast<float>(bufferSize) * 0.5f;
        float phasorInc = (1.0f - ratio) / windowSize;

        phase += phasorInc;
        while (phase >= 1.0f) phase -= 1.0f;
        while (phase < 0.0f)  phase += 1.0f;

        float phase2 = phase + 0.5f;
        if (phase2 >= 1.0f) phase2 -= 1.0f;

        float delay1 = phase * windowSize;
        float delay2 = phase2 * windowSize;

        float out1 = readInterpolated(delay1);
        float out2 = readInterpolated(delay2);

        float weight1 = 1.0f - std::abs(2.0f * phase - 1.0f);
        float weight2 = 1.0f - std::abs(2.0f * phase2 - 1.0f);

        writePos = (writePos + 1) % bufferSize;
        return (out1 * weight1 + out2 * weight2);
    }

private:
    float readInterpolated(float delaySamples)
    {
        float readPos = static_cast<float>(writePos) - delaySamples;
        while (readPos < 0.0f) readPos += static_cast<float>(bufferSize);
        while (readPos >= static_cast<float>(bufferSize)) readPos -= static_cast<float>(bufferSize);

        int idx0 = static_cast<int>(readPos);
        int idx1 = (idx0 + 1) % bufferSize;
        float frac = readPos - static_cast<float>(idx0);

        return buffer[idx0] * (1.0f - frac) + buffer[idx1] * frac;
    }

    double sr = 44100.0;
    int bufferSize = 4410;
    std::vector<float> buffer;
    int writePos = 0;
    float phase = 0.0f;
};

class TapeWowFlutter
{
public:
    void prepare(double sampleRate)
    {
        sr = sampleRate;
        maxDelaySamples = static_cast<int>(sr * 0.02);
        delayLine.assign(maxDelaySamples, 0.0f);
        writeIdx = 0;
        wowPhase = 0.0f;
        flutterPhase = 0.0f;
    }

    float processSample(float input, float depthSamples)
    {
        if (maxDelaySamples <= 2) return input;

        delayLine[writeIdx] = input;

        wowPhase += (1.35f / static_cast<float>(sr));
        if (wowPhase >= 1.0f) wowPhase -= 1.0f;

        flutterPhase += (6.8f / static_cast<float>(sr));
        if (flutterPhase >= 1.0f) flutterPhase -= 1.0f;

        float mod = 0.65f * std::sin(wowPhase * juce::MathConstants<float>::twoPi)
                  + 0.35f * std::sin(flutterPhase * juce::MathConstants<float>::twoPi);

        float delay = 4.0f + (mod + 1.0f) * 0.5f * depthSamples;
        float readPos = static_cast<float>(writeIdx) - delay;
        while (readPos < 0.0f) readPos += static_cast<float>(maxDelaySamples);
        while (readPos >= static_cast<float>(maxDelaySamples)) readPos -= static_cast<float>(maxDelaySamples);

        int idx0 = static_cast<int>(readPos);
        int idx1 = (idx0 + 1) % maxDelaySamples;
        float frac = readPos - static_cast<float>(idx0);

        float out = delayLine[idx0] * (1.0f - frac) + delayLine[idx1] * frac;
        writeIdx = (writeIdx + 1) % maxDelaySamples;
        return out;
    }

private:
    double sr = 44100.0;
    int maxDelaySamples = 882;
    std::vector<float> delayLine;
    int writeIdx = 0;
    float wowPhase = 0.0f;
    float flutterPhase = 0.0f;
};

class Portastudio424Processor : public juce::AudioProcessor
{
public:
    Portastudio424Processor();
    ~Portastudio424Processor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Portastudio 424"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> masterPeakLevel { 0.0f };
    std::atomic<bool> masterClipped { false };

    // Monitora em tempo real quais barramentos (0=Main, 1..4=SC1..SC4) estao ativos / recebendo audio
    std::atomic<bool> busHasSignal[5] { {false}, {false}, {false}, {false}, {false} };
    std::atomic<bool> busEnabledState[5] { {true}, {false}, {false}, {false}, {false} };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    using IIRFilter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::Coefficients<float>;

    IIRFilter eqLow[4][2];
    IIRFilter eqLowMid[4][2];
    IIRFilter eqHighMid[4][2];
    IIRFilter eqHigh[4][2];

    float prevLow[4]     = { -999.0f, -999.0f, -999.0f, -999.0f };
    float prevLowMid[4]  = { -999.0f, -999.0f, -999.0f, -999.0f };
    float prevHighMid[4] = { -999.0f, -999.0f, -999.0f, -999.0f };
    float prevHigh[4]    = { -999.0f, -999.0f, -999.0f, -999.0f };

    IIRFilter tapeToneFilter[2];
    int prevTapeType = -1;

    IIRFilter headBumpFilter[2];
    IIRFilter hissBandFilter[2];

    juce::dsp::Compressor<float> glueCompressor;
    GranularPitchShifter pitchShifter[2];
    TapeWowFlutter wowFlutter[2];

    juce::Random noiseGen;
    float hissPinkState[2] = { 0.0f, 0.0f };
    float hissEnvFollower = 0.0f;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Portastudio424Processor)
};
