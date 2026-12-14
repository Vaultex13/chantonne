#include <juce_audio_utils/juce_audio_utils.h>
#include "Notes.h"
#include "Phone.h"
#include "qrcodegen.hpp"
#include <atomic>

class Processor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    Processor() : AudioProcessor(BusesProperties()
        .withInput("Entree", juce::AudioChannelSet::stereo(), true)
        .withOutput("Sortie", juce::AudioChannelSet::stereo(), true))
    {
        phone.downloadUrl = juce::String("https://github.com/") + CHANTONNE_REPO + "/releases/latest/download/Chantonne.apk";
        phone.onTake = [this](std::vector<float>&& take)
        {
            { const std::lock_guard<std::mutex> guard(takeLock); pendingTake = std::move(take); }
            triggerAsyncUpdate();
        };
        if (PhoneServer::codeFile().existsAsFile()) phone.start();   // deja associe une fois
    }
    ~Processor() override { phone.stop(); cancelPendingUpdate(); }

    PhoneServer phone;
    int phoneTakes = 0;

    // Reglages (lus et ecrits par l'interface uniquement)
    int key = 0, scale = 1, correction = h2m::medium, rhythm = 1;
    double strength = 1.0;

    int theme = 0;
    bool followHost = true;
    std::atomic<float> micLevel { 0.0f };
    std::atomic<double> playBeat { -1.0 };   // tete de lecture de la preecoute (< 0 : rien)

    std::vector<h2m::Note> notes;
    double bpm = 120.0, offsetBeats = -1.0;

    void prepareToPlay(double sr, int) override
    {
        if (sr != sampleRate) { recording = false; written = 0; sampleRate = sr; }
        buffer.resize((size_t) (sr * 120.0));   // 2 minutes maximum
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& l) const override
    {
        const auto in = l.getMainInputChannelSet();
        return in == l.getMainOutputChannelSet()
            && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }

    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) override
    {
        double tempo = liveBpm.load(), offset = -1.0;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                if (auto t = pos->getBpm()) tempo = *t;
                if (pos->getIsPlaying())
                    if (auto ppq = pos->getPpqPosition())
                        offset = *ppq - pos->getPpqPositionOfLastBarStart().orFallback(0.0);
            }
        liveBpm = tempo;

        {
            float sum = 0.0f;
            for (int c = 0; c < getTotalNumInputChannels(); ++c)
                sum = juce::jmax(sum, audio.getRMSLevel(c, 0, audio.getNumSamples()));
            micLevel = sum;
        }

        if (recording)
        {
            int n = written.load();
            if (n == 0) startOffset = std::max(-1.0, offset);
            const int channels = getTotalNumInputChannels();
            for (int i = 0; i < audio.getNumSamples() && n < (int) buffer.size(); ++i)
            {
                float s = 0.0f;
                for (int c = 0; c < channels; ++c) s += audio.getSample(c, i);
                buffer[(size_t) n++] = s / (float) juce::jmax(1, channels);
            }
            written = n;
        }
        // Dans la version autonome, on coupe la sortie pour eviter le larsen.
        if (wrapperType == wrapperType_Standalone) audio.clear();
        render(audio, tempo);
    }

    // Preecoute : un petit synthe joue les notes, avec le bouton ou avec Play de FL.
    void render(juce::AudioBuffer<float>& audio, double tempo)
    {
        double hostBeat = -1.0;
        if (followHost)
            if (auto* head = getPlayHead())
                if (auto pos = head->getPosition())
                    if (pos->getIsPlaying())
                        if (auto ppq = pos->getPpqPosition()) hostBeat = *ppq;

        const juce::SpinLock::ScopedTryLockType guard(lock);
        if (! guard.isLocked()) return;

        const double step = tempo / 60.0 / sampleRate;
        double length = 0.0;
        for (auto& e : song) length = juce::jmax(length, e.end);

        if (restart.exchange(false)) previewBeat = 0.0;
        const bool button = previewing.load() && ! recording;
        const bool host = ! button && ! recording && hostBeat >= 0 && hostBeat < length;
        if (! button && ! host && gain < 0.0001f) { playBeat = -1.0; return; }

        // On remplace le micro par le synthe pendant la lecture.
        if (button || host) audio.clear();
        double beat = button ? previewBeat : hostBeat;

        for (int i = 0; i < audio.getNumSamples(); ++i, beat += step)
        {
            float target = 0.0f;
            if (button || host)
                for (auto& e : song)
                    if (beat >= e.start && beat < e.end - step * sampleRate * 0.012)
                    {
                        frequency = 440.0 * std::pow(2.0, (e.pitch - 69) / 12.0);
                        target = 0.22f * (float) e.velocity / 127.0f;
                        break;
                    }
            gain += (target - gain) * 0.004f;
            phase = std::fmod(phase + juce::MathConstants<double>::twoPi * frequency / sampleRate,
                              juce::MathConstants<double>::twoPi);
            const float s = gain * (float) (std::sin(phase) + 0.35 * std::sin(2 * phase) + 0.15 * std::sin(3 * phase));
            for (int c = 0; c < audio.getNumChannels(); ++c) audio.addSample(c, i, s);
        }
        if (button)
        {
            previewBeat = beat;
            if (beat >= length) previewing = false;
        }
        playBeat = (button || host) && beat < length ? beat : -1.0;
    }

    // A appeler apres chaque changement de notes ou de reglage.
    void publish()
    {
        auto next = events();
        const juce::SpinLock::ScopedLockType guard(lock);
        song.swap(next);
    }
    void togglePreview()
    {
        if (previewing) previewing = false;
        else if (! notes.empty() && ! recording) { restart = true; previewing = true; }
    }
    bool isPreviewing() const { return previewing; }

    // Hauteur chantee en ce moment (-1 si silence), pour l'animation.
    float livePitch() const
    {
        const int n = written.load();
        const int size = (int) (sampleRate * 0.07);
        if (n < size) return -1.0f;
        const float* x = buffer.data() + (n - size);
        const int factor = juce::jmax(1, juce::roundToInt(sampleRate / 12000.0));
        const double rate = sampleRate / factor;
        std::vector<float> d((size_t) (size / factor));
        double energy = 0.0;
        for (size_t i = 0; i < d.size(); ++i)
        {
            float s = 0.0f;
            for (int k = 0; k < factor; ++k) s += x[i * (size_t) factor + (size_t) k];
            d[i] = s / (float) factor;
            energy += (double) d[i] * d[i];
        }
        const int minTau = (int) (rate / 1000.0), maxTau = (int) (rate / 65.0);
        const int window = (int) d.size() - maxTau - 1;
        if (window < 100 || std::sqrt(energy / (double) d.size()) < 0.008) return -1.0f;
        const float period = h2m::yin(d.data(), window, minTau, maxTau);
        return period > 0 ? (float) (69.0 + 12.0 * std::log2(rate / period / 440.0)) : -1.0f;
    }

    void startRecording() { received = false; previewing = false; notes.clear(); publish(); written = 0; recording = true; }
    void stopRecording()
    {
        recording = false;
        bpm = liveBpm;
        offsetBeats = startOffset;
        notes = h2m::detect(buffer.data(), written.load(), sampleRate);
        publish();
    }
    bool isRecording() const { return recording; }
    double recordedSeconds() const { return received ? 1.0 : written / sampleRate; }

    std::vector<h2m::Event> events() const
    {
        static const double grids[] = { 0.0, 1.0, 0.5, 0.25, 1.0 / 3.0, 1.0 / 6.0 };
        const double grid = grids[juce::jlimit(0, 5, rhythm)];
        return h2m::arrange(notes, bpm, offsetBeats, key, scale == 1, correction, grid, strength);
    }

    juce::File writeMidi() const
    {
        juce::MidiMessageSequence track;
        track.addEvent(juce::MidiMessage::tempoMetaEvent((int) (60000000.0 / bpm)), 0.0);
        for (auto& e : events())
        {
            track.addEvent(juce::MidiMessage::noteOn(1, e.pitch, (juce::uint8) e.velocity), e.start * 960.0);
            track.addEvent(juce::MidiMessage::noteOff(1, e.pitch), e.end * 960.0);
        }
        track.updateMatchedPairs();
        juce::MidiFile midi;
        midi.setTicksPerQuarterNote(960);
        midi.addTrack(track);

        auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                        .getNonexistentChildFile("Chantonne", ".mid");
        juce::FileOutputStream stream(file);
        if (stream.openedOk()) midi.writeTo(stream);
        return file;
    }

    void getStateInformation(juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream out(data, false);
        out.writeInt(key); out.writeInt(scale); out.writeInt(correction); out.writeInt(rhythm);
        out.writeDouble(strength);
        out.writeInt(theme); out.writeInt(followHost ? 1 : 0);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (size < 24) return;
        juce::MemoryInputStream in(data, (size_t) size, false);
        key = in.readInt(); scale = in.readInt(); correction = in.readInt(); rhythm = in.readInt();
        strength = in.readDouble();
        if (size >= 32) { theme = in.readInt(); followHost = in.readInt() != 0; }
        publish();
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Chantonne"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

private:
    // Une prise est arrivee du telephone (traitee sur le thread de l'interface).
    void handleAsyncUpdate() override
    {
        std::vector<float> take;
        { const std::lock_guard<std::mutex> guard(takeLock); take.swap(pendingTake); }
        if (take.empty() || recording) return;
        previewing = false;
        received = true;
        bpm = liveBpm;
        offsetBeats = -1.0;
        notes = h2m::detect(take.data(), (int) take.size(), 44100.0);
        ++phoneTakes;
        publish();
    }

    std::mutex takeLock;
    std::vector<float> pendingTake;
    bool received = false;
    juce::SpinLock lock;
    std::vector<h2m::Event> song;
    std::atomic<bool> previewing { false }, restart { false };
    double previewBeat = 0.0, phase = 0.0, frequency = 440.0;
    float gain = 0.0f;

    std::vector<float> buffer;
    double sampleRate = 44100.0;
    std::atomic<bool> recording { false };
    std::atomic<int> written { 0 };
    std::atomic<double> liveBpm { 120.0 }, startOffset { -1.0 };
};

#include "Editor.h"

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
