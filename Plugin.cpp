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
        const juce::String repo(CHANTONNE_REPO);
        phone.pageUrl = "https://" + repo.upToFirstOccurrenceOf("/", false, false).toLowerCase() + ".github.io/"
                        + repo.fromFirstOccurrenceOf("/", false, false) + "/";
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
    int key = 12, scale = 1, correction = h2m::medium, rhythm = 6;   // key 12 : automatique
    int mode = 0, kickGrid = 5;                                      // mode 1 : KickRoll ; grille 5 : 1/6 beat, 6 : 1/4 beat
    double strength = 1.0, userBpm = 0.0, latencyMs = 0.0;           // userBpm 0 : celui du projet
    std::atomic<bool> metronome { false };
    std::atomic<int> countIn { 0 };          // temps restants avant le debut de la prise
    bool takeIsKick = false;
    bool quantize = true;
    int uiWidth = 1000;             // taille de la fenetre
    std::vector<float> wave;        // forme d'onde de la derniere prise
    double waveSeconds = 0.0;

    // Pas de la grille en temps (noires), avec les noms de FL Studio.
    double grid() const
    {
        static const double steps[] = { 1.0 / 24, 1.0 / 16, 1.0 / 12, 1.0 / 8, 0.25, 1.0 / 6, 0.25, 1.0 / 3, 0.5, 1.0, 4.0 };
        return steps[juce::jlimit(0, 10, takeIsKick ? kickGrid : rhythm)];
    }

    using Notes = std::vector<h2m::Note>;
    std::vector<Notes> undoStack, redoStack;
    void remember()
    {
        undoStack.push_back(notes);
        if (undoStack.size() > 100) undoStack.erase(undoStack.begin());
        redoStack.clear();
    }
    void undo() { swapWith(undoStack, redoStack); }
    void redo() { swapWith(redoStack, undoStack); }

    double playBpm() const { return userBpm > 0 ? userBpm : liveBpm.load(); }

    void detectedKey(int& k, bool& minor) const
    {
        if (key < 12) { k = key; minor = scale == 1; }
        else h2m::detectKey(notes, k, minor);
    }

    int theme = 4;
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
            if (n == 0 && ! clicking) startOffset = std::max(-1.0, offset);
            const int channels = getTotalNumInputChannels();
            for (int i = 0; i < audio.getNumSamples() && n < (int) buffer.size(); ++i)
            {
                // pendant le decompte, on n'enregistre pas
                if (clicking && clock + i * recordBpm / 60.0 / sampleRate < 4.0) continue;
                float s = 0.0f;
                for (int c = 0; c < channels; ++c) s += audio.getSample(c, i);
                buffer[(size_t) n++] = s / (float) juce::jmax(1, channels);
            }
            written = n;
        }
        // Dans la version autonome, on coupe la sortie pour eviter le larsen.
        if (wrapperType == wrapperType_Standalone) audio.clear();
        render(audio, userBpm > 0 ? userBpm : tempo);
        if (recording && clicking) click(audio);
    }

    // Metronome : accent sur le premier temps de la mesure.
    void click(juce::AudioBuffer<float>& audio)
    {
        const double step = recordBpm / 60.0 / sampleRate;
        audio.clear();
        for (int i = 0; i < audio.getNumSamples(); ++i, clock += step)
        {
            const double since = (clock - std::floor(clock)) / step / sampleRate;   // secondes depuis le temps
            if (since > 0.03) continue;
            const double f = ((int) clock) % 4 == 0 ? 1760.0 : 1175.0;
            const float s = (float) (0.3 * std::sin(juce::MathConstants<double>::twoPi * f * since) * (1.0 - since / 0.03));
            for (int c = 0; c < audio.getNumChannels(); ++c) audio.addSample(c, i, s);
        }
        countIn = clock < 4.0 ? 4 - (int) clock : 0;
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
            if (kickSong)
            {
                double age = -1.0;
                float level = 0.0f;
                if (button || host)
                    for (auto& e : song)
                        if (beat >= e.start) { age = (beat - e.start) / (step * sampleRate); level = (float) e.velocity / 127.0f; }
                        else break;
                if (age >= 0 && age < 0.22)
                {
                    const double f = 48.0 + 160.0 * std::exp(-age * 35.0);
                    if (age < 1.5 / sampleRate) phase = 0.0;
                    phase += juce::MathConstants<double>::twoPi * f / sampleRate;
                    const float k = (float) (std::sin(phase) * std::exp(-age * 14.0) * juce::jmin(1.0, age * 500.0)) * 0.6f * level;
                    for (int c = 0; c < audio.getNumChannels(); ++c) audio.addSample(c, i, k);
                }
                continue;
            }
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
        kickSong = takeIsKick;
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

    void startRecording()
    {
        remember();
        received = false;
        previewing = false;
        notes.clear();
        wave.clear();
        publish();
        recording = false;
        written = 0;
        recordBpm = playBpm();
        clicking = metronome.load();
        clock = 0.0;
        countIn = clicking ? 4 : 0;
        if (clicking) startOffset = 0.0;
        recording = true;
    }
    void stopRecording()
    {
        recording = false;
        countIn = 0;
        bpm = recordBpm;
        offsetBeats = startOffset;
        analyse(buffer.data(), written.load(), sampleRate);
    }
    bool isRecording() const { return recording; }
    double recordedSeconds() const { return received ? 1.0 : written / sampleRate; }

    std::vector<h2m::Event> events() const
    {
        // Le recalage compense le retard du micro quand on suit le metronome.
        const double late = offsetBeats >= 0 ? latencyMs / 1000.0 : 0.0;
        auto shifted = notes;
        for (auto& n : shifted) { n.start = juce::jmax(0.0, n.start - late); n.end = juce::jmax(n.start + 0.01, n.end - late); }
        if (takeIsKick)
            return h2m::arrangeHits(shifted, bpm, offsetBeats, quantize ? grid() : 0.0, strength);
        int k = 0;
        bool minor = false;
        detectedKey(k, minor);
        return h2m::arrange(shifted, bpm, offsetBeats, k, minor, correction, quantize ? grid() : 0.0, strength);
    }

    juce::File writeMidi() const
    {
        juce::MidiMessageSequence track;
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

    // Reglages et notes sont enregistres avec le projet FL.
    void getStateInformation(juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream out(data, false);
        out.writeInt(0x43484e32);
        for (int v : { key, scale, correction, rhythm, mode, kickGrid, theme, (int) followHost,
                       (int) metronome.load(), (int) takeIsKick }) out.writeInt(v);
        for (double v : { strength, userBpm, latencyMs, bpm, offsetBeats }) out.writeDouble(v);
        out.writeInt((int) notes.size());
        for (auto& n : notes)
        {
            out.writeDouble(n.start); out.writeDouble(n.end);
            out.writeFloat(n.pitch); out.writeFloat(n.level); out.writeInt(n.manual);
        }
        out.writeInt(quantize ? 1 : 0);
        out.writeInt(uiWidth);
    }
    void setStateInformation(const void* data, int size) override
    {
        juce::MemoryInputStream in(data, (size_t) size, false);
        if (size < 8 || in.readInt() != 0x43484e32) return;
        key = in.readInt(); scale = in.readInt(); correction = in.readInt(); rhythm = in.readInt();
        mode = in.readInt(); kickGrid = in.readInt(); theme = in.readInt(); followHost = in.readInt() != 0;
        metronome = in.readInt() != 0; takeIsKick = in.readInt() != 0;
        strength = in.readDouble(); userBpm = in.readDouble(); latencyMs = in.readDouble();
        bpm = in.readDouble(); offsetBeats = in.readDouble();
        const int count = juce::jlimit(0, 20000, in.readInt());
        notes.clear();
        for (int i = 0; i < count && ! in.isExhausted(); ++i)
        {
            h2m::Note n;
            n.start = in.readDouble(); n.end = in.readDouble();
            n.pitch = in.readFloat(); n.level = in.readFloat(); n.manual = in.readInt();
            notes.push_back(n);
        }
        if (! in.isExhausted()) quantize = in.readInt() != 0;
        else
        {
            // projet enregistre avec la version precedente : anciennes listes de grilles
            static const int old[] = { 6, 9, 8, 6, 7, 5 };
            quantize = rhythm != 0 && kickGrid != 0;
            rhythm = old[juce::jlimit(0, 5, rhythm)];
            kickGrid = juce::jlimit(0, 10, kickGrid - 1);
        }
        if (! in.isExhausted()) uiWidth = juce::jlimit(800, 1800, in.readInt());
        wave.clear();
        received = ! notes.empty();
        undoStack.clear(); redoStack.clear();
        publish();
        ++revision;
    }
    int revision = 0;   // pour que l'interface se mette a jour apres un chargement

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
        remember();
        previewing = false;
        received = true;
        bpm = playBpm();
        offsetBeats = -1.0;
        analyse(take.data(), (int) take.size(), 44100.0);
        ++phoneTakes;
    }

    void analyse(const float* audio, int size, double rate)
    {
        takeIsKick = mode == 1;
        wave.assign(900, 0.0f);
        waveSeconds = size / rate;
        for (int i = 0; i < size; ++i)
        {
            auto& w = wave[(size_t) ((double) i * 900.0 / size)];
            w = juce::jmax(w, std::abs(audio[i]));
        }
        notes = takeIsKick ? h2m::detectHits(audio, size, rate) : h2m::detect(audio, size, rate);
        publish();
    }

    void swapWith(std::vector<Notes>& from, std::vector<Notes>& to)
    {
        if (from.empty() || recording) return;
        to.push_back(notes);
        notes = from.back();
        from.pop_back();
        publish();
    }

    double clock = 0.0, recordBpm = 120.0;
    std::atomic<bool> clicking { false };
    bool kickSong = false;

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
