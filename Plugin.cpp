#include <juce_audio_utils/juce_audio_utils.h>
#include "Notes.h"
#include <atomic>

class Processor : public juce::AudioProcessor
{
public:
    Processor() : AudioProcessor(BusesProperties()
        .withInput("Entree", juce::AudioChannelSet::stereo(), true)
        .withOutput("Sortie", juce::AudioChannelSet::stereo(), true)) {}

    // Reglages (lus et ecrits par l'interface uniquement)
    int key = 0, scale = 1, correction = h2m::medium, rhythm = 1;
    double strength = 1.0;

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
    }

    void startRecording() { notes.clear(); written = 0; recording = true; }
    void stopRecording()
    {
        recording = false;
        bpm = liveBpm;
        offsetBeats = startOffset;
        notes = h2m::detect(buffer.data(), written.load(), sampleRate);
    }
    bool isRecording() const { return recording; }
    double recordedSeconds() const { return written / sampleRate; }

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
    }
    void setStateInformation(const void* data, int size) override
    {
        if (size < 24) return;
        juce::MemoryInputStream in(data, (size_t) size, false);
        key = in.readInt(); scale = in.readInt(); correction = in.readInt(); rhythm = in.readInt();
        strength = in.readDouble();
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
    std::vector<float> buffer;
    double sampleRate = 44100.0;
    std::atomic<bool> recording { false };
    std::atomic<int> written { 0 };
    std::atomic<double> liveBpm { 120.0 }, startOffset { -1.0 };
};

//==============================================================================
struct DragZone : juce::Component
{
    std::function<void()> onDrag;
    bool ready = false, started = false;
    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(ready ? juce::Colour(0xff2e7d5b) : juce::Colour(0xff33343a));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(juce::Colours::white.withAlpha(ready ? 1.0f : 0.4f));
        g.setFont(16.0f);
        g.drawText(juce::String::fromUTF8("Glisser le MIDI vers FL Studio"), getLocalBounds(), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent&) override { started = false; }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (ready && ! started && e.getDistanceFromDragStart() > 6 && onDrag) { started = true; onDrag(); }
    }
};

class Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), proc(owner)
    {
        addAndMakeVisible(record);
        record.onClick = [this]
        {
            if (proc.isRecording())
            {
                record.setEnabled(false);
                proc.stopRecording();
                record.setEnabled(true);
            }
            else proc.startRecording();
            refresh();
        };

        const char* names[] = { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        for (int i = 0; i < 12; ++i) key.addItem(names[i], i + 1);
        scale.addItemList({ "Majeur", "Mineur" }, 1);
        correction.addItemList({ "Correction : off", "Correction : medium", "Correction : hard" }, 1);
        rhythm.addItemList({ "Rythme libre", "1/4", "1/8", "1/16", "Triolets 1/8", "Triolets 1/16" }, 1);

        auto setup = [this](juce::ComboBox& box, int& value)
        {
            addAndMakeVisible(box);
            box.setSelectedId(value + 1, juce::dontSendNotification);
            box.onChange = [this, &box, &value] { value = box.getSelectedId() - 1; refresh(); };
        };
        setup(key, proc.key); setup(scale, proc.scale);
        setup(correction, proc.correction); setup(rhythm, proc.rhythm);

        addAndMakeVisible(strength);
        strength.setRange(0, 100, 1);
        strength.setValue(proc.strength * 100.0, juce::dontSendNotification);
        strength.setTextValueSuffix(" % calage");
        strength.setTextBoxStyle(juce::Slider::TextBoxRight, false, 90, 22);
        strength.onValueChange = [this] { proc.strength = strength.getValue() / 100.0; refresh(); };

        addAndMakeVisible(drag);
        drag.onDrag = [this]
        {
            const auto file = proc.writeMidi();
            performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
        };

        setSize(640, 390);
        refresh();
        startTimerHz(10);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(12);
        record.setBounds(r.removeFromTop(48));
        r.removeFromTop(8);
        auto row = r.removeFromTop(28);
        const int w = row.getWidth() / 4;
        for (auto* box : { &key, &scale, &correction, &rhythm }) box->setBounds(row.removeFromLeft(w).reduced(3, 0));
        r.removeFromTop(6);
        strength.setBounds(r.removeFromTop(26));
        r.removeFromTop(8);
        drag.setBounds(r.removeFromBottom(46));
        r.removeFromBottom(8);
        roll = r;
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff1d1e22));
        g.setColour(juce::Colour(0xff121316));
        g.fillRect(roll);
        const auto events = proc.events();
        if (events.empty())
        {
            g.setColour(juce::Colours::grey);
            g.setFont(15.0f);
            const auto text = proc.isRecording() ? "Chante..."
                            : proc.recordedSeconds() > 0 ? "Aucune note detectee : verifie le micro"
                            : "Les notes apparaitront ici";
            g.drawText(text, roll, juce::Justification::centred);
            return;
        }
        int low = 127, high = 0;
        double total = 4.0;
        for (auto& e : events) { low = std::min(low, e.pitch); high = std::max(high, e.pitch); total = std::max(total, e.end); }
        const float rowH = (float) roll.getHeight() / (float) (high - low + 3);
        const float beatW = (float) roll.getWidth() / (float) total;
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        for (int b = 0; b <= (int) total; ++b) g.drawVerticalLine(roll.getX() + (int) (b * beatW), (float) roll.getY(), (float) roll.getBottom());
        for (auto& e : events)
        {
            juce::Rectangle<float> n((float) roll.getX() + (float) e.start * beatW,
                                     (float) roll.getY() + (float) (high + 1 - e.pitch) * rowH,
                                     juce::jmax(2.0f, (float) (e.end - e.start) * beatW - 1.0f), rowH);
            g.setColour(juce::Colour(0xff6fd3a5));
            g.fillRect(n);
            g.setColour(juce::Colours::black);
            g.setFont(juce::jmin(13.0f, rowH));
            if (n.getWidth() > 24 && rowH > 9)
                g.drawText(juce::MidiMessage::getMidiNoteName(e.pitch, true, true, 5), n, juce::Justification::centred);
        }
    }

private:
    void refresh()
    {
        record.setButtonText(proc.isRecording()
            ? "STOP  (" + juce::String(proc.recordedSeconds(), 1) + " s)" : juce::String("ENREGISTRER"));
        record.setColour(juce::TextButton::buttonColourId, proc.isRecording() ? juce::Colour(0xffc62828) : juce::Colour(0xff44464f));
        drag.ready = ! proc.isRecording() && ! proc.notes.empty();
        drag.repaint();
        repaint();
    }
    void timerCallback() override { if (proc.isRecording()) refresh(); }

    Processor& proc;
    juce::TextButton record;
    juce::ComboBox key, scale, correction, rhythm;
    juce::Slider strength;
    DragZone drag;
    juce::Rectangle<int> roll;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
