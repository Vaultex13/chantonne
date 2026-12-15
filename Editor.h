// Interface animee de Chantonne. Incluse par Plugin.cpp apres la classe Processor.
#pragma once

struct Theme
{
    const char* name;
    juce::Colour top, bottom, panel, accent, accent2, text;
    float corner;
};

inline const Theme& themeAt(int i)
{
    static const Theme themes[] = {
        { "Synthwave",     juce::Colour(0xff14052e), juce::Colour(0xff5b1466), juce::Colour(0xd0100422),
          juce::Colour(0xffff2fa8), juce::Colour(0xff23e6ff), juce::Colours::white, 8.0f },
        { "Dark",          juce::Colour(0xff050505), juce::Colour(0xff1c0406), juce::Colour(0xe00e0e0e),
          juce::Colour(0xffe0182d), juce::Colour(0xffff6a4d), juce::Colour(0xfff0e6e6), 3.0f },
        { "\xc3\x89pur\xc3\xa9", juce::Colour(0xfff7f6f2), juce::Colour(0xffeceae4), juce::Colour(0xffffffff),
          juce::Colour(0xff2b2b30), juce::Colour(0xff5b7cfa), juce::Colour(0xff232327), 12.0f },
        { "Frutiger Aero", juce::Colour(0xff3fa9f5), juce::Colour(0xffd4f4ff), juce::Colour(0xb0ffffff),
          juce::Colour(0xff12a3e8), juce::Colour(0xff55c522), juce::Colour(0xff063b5c), 16.0f },
    };
    return themes[juce::jlimit(0, 3, i)];
}

inline juce::String utf(const char* s) { return juce::String::fromUTF8(s); }

// Aspect des boutons, menus et curseur selon le theme.
struct Skin : juce::LookAndFeel_V4
{
    int index = 0;
    const Theme& t() const { return themeAt(index); }

    void apply(int i)
    {
        index = i;
        setColour(juce::ComboBox::textColourId, t().text);
        setColour(juce::ComboBox::arrowColourId, t().accent);
        setColour(juce::PopupMenu::backgroundColourId, t().panel.withAlpha(1.0f));
        setColour(juce::PopupMenu::textColourId, t().text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, t().accent);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxTextColourId, t().text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::trackColourId, t().accent);
        setColour(juce::Slider::backgroundColourId, t().text.withAlpha(0.15f));
        setColour(juce::Slider::thumbColourId, t().accent2);
        setColour(juce::ToggleButton::textColourId, t().text);
        setColour(juce::ToggleButton::tickColourId, t().accent);
        setColour(juce::ToggleButton::tickDisabledColourId, t().text.withAlpha(0.4f));
    }

    void pill(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) const
    {
        const float corner = juce::jmin(t().corner, r.getHeight() * 0.5f);
        g.setColour(c);
        g.fillRoundedRectangle(r, corner);
        if (index == 3)   // reflet "verre"
        {
            g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.75f), 0, r.getY(),
                                                   juce::Colours::white.withAlpha(0.05f), 0, r.getCentreY(), false));
            g.fillRoundedRectangle(r.reduced(2.0f).withHeight(r.getHeight() * 0.48f), corner);
        }
        g.setColour(t().accent.withAlpha(0.45f));
        g.drawRoundedRectangle(r, corner, 1.0f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool) override
    {
        auto c = b.getToggleState() ? t().accent : t().panel;
        if (over) c = c.interpolatedWith(t().accent2, 0.3f);
        pill(g, b.getLocalBounds().toFloat().reduced(1.0f), c);
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour((b.getToggleState() ? juce::Colours::white : t().text).withAlpha(b.isEnabled() ? 1.0f : 0.35f));
        g.setFont(15.0f);
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        pill(g, juce::Rectangle<int>(w, h).toFloat().reduced(1.0f), t().panel);
        juce::Path arrow;
        arrow.addTriangle(w - 18.0f, h * 0.42f, w - 8.0f, h * 0.42f, w - 13.0f, h * 0.64f);
        g.setColour(t().accent);
        g.fillPath(arrow);
    }
};

// Gros bouton rond qui pulse avec la voix.
struct RecordButton : juce::Button
{
    Skin& skin;
    float level = 0.0f, time = 0.0f;
    bool active = false;
    int count = 0;
    explicit RecordButton(Skin& s) : juce::Button("Enregistrer"), skin(s) {}

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto& t = skin.t();
        const auto c = getLocalBounds().toFloat().getCentre();
        const float base = (float) getWidth() * 0.30f * (down ? 0.94f : over ? 1.04f : 1.0f);
        auto circle = [&](float r) { return juce::Rectangle<float>(2 * r, 2 * r).withCentre(c); };

        if (active)
            for (int k = 0; k < 3; ++k)   // ondes
            {
                const float p = std::fmod(time * 0.9f + (float) k / 3.0f, 1.0f);
                g.setColour(t.accent.withAlpha((1.0f - p) * 0.55f));
                g.drawEllipse(circle(base + p * ((float) getWidth() * 0.5f - base - 2.0f)), 2.0f + level * 14.0f);
            }
        const float r = base * (1.0f + (active ? juce::jmin(0.25f, level * 1.5f) : 0.025f * std::sin(time * 2.0f)));
        g.setColour(t.accent.withAlpha(0.25f));
        g.fillEllipse(circle(r + 8.0f));
        g.setGradientFill(juce::ColourGradient(t.accent.brighter(0.5f), c.x, c.y - r, t.accent.darker(0.3f), c.x, c.y + r, false));
        g.fillEllipse(circle(r));
        if (skin.index == 3)
        {
            g.setColour(juce::Colours::white.withAlpha(0.5f));
            g.fillEllipse(c.x - r * 0.62f, c.y - r * 0.86f, r * 1.24f, r * 0.7f);
        }
        g.setColour(juce::Colours::white);
        if (count > 0)
        {
            g.setFont(juce::Font(juce::FontOptions(r, juce::Font::bold)));
            g.drawText(juce::String(count), circle(r), juce::Justification::centred);
        }
        else if (active) g.fillRoundedRectangle(circle(r * 0.36f), 4.0f);   // stop
        else                                                         // micro
        {
            g.fillRoundedRectangle(c.x - r * 0.17f, c.y - r * 0.52f, r * 0.34f, r * 0.66f, r * 0.17f);
            juce::Path arc;
            arc.addCentredArc(c.x, c.y - r * 0.10f, r * 0.34f, r * 0.40f, 0, juce::MathConstants<float>::halfPi,
                              juce::MathConstants<float>::pi * 1.5f, true);
            g.strokePath(arc, juce::PathStrokeType(r * 0.08f));
            g.fillRect(c.x - r * 0.04f, c.y + r * 0.30f, r * 0.08f, r * 0.20f);
            g.fillRect(c.x - r * 0.20f, c.y + r * 0.47f, r * 0.40f, r * 0.08f);
        }
    }
};

struct DragZone : juce::Component
{
    Skin& skin;
    std::function<void()> onDrag;
    bool ready = false, started = false;
    float time = 0.0f;
    explicit DragZone(Skin& s) : skin(s) {}

    void paint(juce::Graphics& g) override
    {
        const auto& t = skin.t();
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        skin.pill(g, r, ready ? t.accent2.withAlpha(0.85f) : t.panel);
        if (ready)
        {
            g.setColour(juce::Colours::white.withAlpha(0.35f + 0.35f * std::sin(time * 3.0f)));
            g.drawRoundedRectangle(r.reduced(3.0f), juce::jmin(t.corner, 18.0f), 2.0f);
        }
        g.setColour(ready ? (skin.index == 0 ? juce::Colour(0xff14052e) : juce::Colours::white)
                          : t.text.withAlpha(0.4f));
        g.setFont(juce::Font(juce::FontOptions(16.0f, juce::Font::bold)));
        g.drawText(utf("Glisser le MIDI vers FL Studio  \xe2\x86\x92"), getLocalBounds(), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent&) override { started = false; }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (ready && ! started && e.getDistanceFromDragStart() > 6 && onDrag) { started = true; onDrag(); }
    }
};

// Panneau "Se connecter" : les deux QR codes.
struct ConnectPanel : juce::Component
{
    Processor& proc;
    Skin& skin;
    juce::TextButton close, other;
    int address = 0;

    ConnectPanel(Processor& p, Skin& s) : proc(p), skin(s)
    {
        close.setButtonText("Fermer");
        other.setButtonText("Autre adresse");
        addAndMakeVisible(close);
        addAndMakeVisible(other);
        close.onClick = [this] { setVisible(false); };
        other.onClick = [this] { ++address; repaint(); };
    }

    void resized() override
    {
        close.setBounds(getWidth() - 130, getHeight() - 54, 110, 34);
        other.setBounds(20, getHeight() - 54, 150, 34);
    }

    static void drawQr(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area)
    {
        const auto qr = qrcodegen::QrCode::encodeText(text.toRawUTF8(), qrcodegen::QrCode::Ecc::MEDIUM);
        const int cell = area.getWidth() / (qr.getSize() + 8);
        const int side = cell * qr.getSize();
        const auto box = area.withSizeKeepingCentre(side, side);
        g.setColour(juce::Colours::white);
        g.fillRect(box.expanded(cell * 4));
        g.setColour(juce::Colours::black);
        for (int y = 0; y < qr.getSize(); ++y)
            for (int x = 0; x < qr.getSize(); ++x)
                if (qr.getModule(x, y)) g.fillRect(box.getX() + x * cell, box.getY() + y * cell, cell, cell);
    }

    void paint(juce::Graphics& g) override
    {
        const auto& t = skin.t();
        g.fillAll(t.panel.withAlpha(1.0f));
        g.setColour(t.text);
        g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
        g.drawText(utf("Se connecter au t\xc3\xa9l\xc3\xa9phone"), 0, 16, getWidth(), 30, juce::Justification::centred);

        const auto ips = PhoneServer::addresses();
        if (! proc.phone.running() || ips.isEmpty())
        {
            g.setFont(16.0f);
            g.drawText(utf("Pas de r\xc3\xa9seau : v\xc3\xa9rifie le Wi-Fi puis rouvre ce panneau"),
                       getLocalBounds(), juce::Justification::centred);
            return;
        }
        const auto ip = ips[address % ips.size()];
        const int half = getWidth() / 2;
        g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
        g.drawText(utf("Page web (iPhone et Android)"), 0, 62, half + 90, 24, juce::Justification::centred);
        drawQr(g, proc.phone.webUrl(ip), { (half + 90 - 320) / 2, 94, 320, 320 });
        g.setColour(t.text.withAlpha(0.7f));
        g.setFont(14.0f);
        g.drawText(utf("Secours : appli Android"), half + 90, 110, half - 100, 20, juce::Justification::centred);
        drawQr(g, proc.phone.downloadUrl, { half + 90 + (half - 100 - 130) / 2, 138, 130, 130 });
        drawQr(g, proc.phone.pairUrl(ip), { half + 90 + (half - 100 - 130) / 2, 274, 130, 130 });
        g.setColour(t.text.withAlpha(0.7f));
        g.drawText(utf("a. installer"), half + 90, 252, half - 100, 18, juce::Justification::centred);
        g.drawText(utf("b. associer"), half + 90, 406, half - 100, 18, juce::Justification::centred);
        g.setColour(t.text);
        g.setFont(14.0f);
        g.drawText(utf("M\xc3\xaame Wi-Fi pour le t\xc3\xa9l\xc3\xa9phone et le PC.  Adresse : ") + ip,
                   0, 430, getWidth(), 22, juce::Justification::centred);
        g.drawText(utf(proc.phoneTakes > 0 ? "\xe2\x9c\x93 Prise re\xc3\xa7ue ! Ferme ce panneau pour la voir"
                                           : "En attente d'une prise..."),
                   0, 456, getWidth(), 22, juce::Justification::centred);
    }
};

class Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), proc(owner)
    {
        skin.apply(proc.theme);
        setLookAndFeel(&skin);

        addAndMakeVisible(record);
        record.onClick = [this]
        {
            if (proc.isRecording()) { proc.stopRecording(); shown.clear(); levels.clear(); }
            else { proc.startRecording(); trail.clear(); levels.clear(); shown.clear(); }
            refresh();
        };

        const char* noteNames[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        for (int i = 0; i < 12; ++i) key.addItem(utf(noteNames[i]), i + 1);
        key.addItem("Auto", 13);
        const juce::StringArray snaps { "1/6 step", "1/4 step", "1/3 step", "1/2 step", "Step",
                                        "1/6 beat", "1/4 beat", "1/3 beat", "1/2 beat", "Beat", "Bar" };
        rhythm.addItemList(snaps, 1);
        kickGrid.addItemList(snaps, 1);

        addAndMakeVisible(quantize);
        quantize.onClick = [this] { proc.quantize = ! proc.quantize; refresh(); };

        scale.addItemList({ "Majeur", "Mineur" }, 1);
        for (int i = 0; i < 4; ++i) themes.addItem(utf(themeAt(i).name), i + 1);

        auto setup = [this](juce::ComboBox& box, int& value)
        {
            addAndMakeVisible(box);
            box.setSelectedId(value + 1, juce::dontSendNotification);
            box.onChange = [this, &box, &value] { value = box.getSelectedId() - 1; skin.apply(proc.theme); sendLookAndFeelChange(); refresh(); };
        };
        setup(key, proc.key); setup(scale, proc.scale); setup(rhythm, proc.rhythm); setup(themes, proc.theme);
        setup(kickGrid, proc.kickGrid);

        const char* modeNames[] = { "M\xc3\xa9lodie", "KickRoll" };
        for (int i = 0; i < 2; ++i)
        {
            modes2[i].setButtonText(utf(modeNames[i]));
            addAndMakeVisible(modes2[i]);
            modes2[i].onClick = [this, i] { proc.mode = i; refresh(); };
        }
        undo.setButtonText("Annuler");
        redo.setButtonText(utf("R\xc3\xa9tablir"));
        addAndMakeVisible(undo);
        addAndMakeVisible(redo);
        undo.onClick = [this] { proc.undo(); refresh(); };
        redo.onClick = [this] { proc.redo(); refresh(); };

        addAndMakeVisible(metronome);
        metronome.setButtonText(utf("M\xc3\xa9tronome + d\xc3\xa9""compte"));
        metronome.onClick = [this] { proc.metronome = metronome.getToggleState(); };

        auto bar = [this](juce::Slider& s)
        {
            addAndMakeVisible(s);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 82, 22);
        };
        bar(tempo);
        tempo.setRange(39, 260, 1);
        tempo.textFromValueFunction = [](double v) { return v < 40 ? juce::String("Projet") : juce::String((int) v); };
        tempo.valueFromTextFunction = [](const juce::String& t) { return t.getDoubleValue(); };
        tempo.onValueChange = [this] { proc.userBpm = tempo.getValue() < 40 ? 0.0 : tempo.getValue(); };
        addAndMakeVisible(calibrate);
        calibrate.setButtonText("Calibrer");
        calibrate.setTooltip("Enregistre un son sur chaque clic, puis appuie ici");
        calibrate.onClick = [this]
        {
            const double ms = h2m::measureLatency(proc.notes, proc.bpm);
            if (ms >= 0 && proc.offsetBeats >= 0) { proc.latencyMs = std::round(ms); sync(); refresh(); }
            else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Calibrer",
                utf("Active le m\xc3\xa9tronome, enregistre un son court sur chaque clic (au moins 4), puis appuie sur Calibrer."), "OK", this);
        };
        bar(latency);
        latency.setRange(0, 200, 1);
        latency.textFromValueFunction = [](double v) { return juce::String((int) v) + " ms"; };
        latency.valueFromTextFunction = [](const juce::String& t) { return t.retainCharacters("0123456789").getDoubleValue(); };
        latency.onValueChange = [this] { proc.latencyMs = latency.getValue(); refresh(); };
        sync();

        const char* modes[] = { "Off", "Medium", "Hard" };
        for (int i = 0; i < 3; ++i)
        {
            correction[i].setButtonText(modes[i]);
            addAndMakeVisible(correction[i]);
            correction[i].onClick = [this, i] { proc.correction = i; refresh(); };
        }

        addAndMakeVisible(strength);
        strength.setRange(0, 100, 1);
        strength.setValue(proc.strength * 100.0, juce::dontSendNotification);
        strength.setTextValueSuffix(" %");
        strength.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 22);
        strength.onValueChange = [this] { proc.strength = strength.getValue() / 100.0; refresh(); };

        addAndMakeVisible(listen);
        listen.onClick = [this] { proc.togglePreview(); refresh(); };

        addAndMakeVisible(follow);
        follow.setButtonText("Suivre Play de FL");
        follow.setToggleState(proc.followHost, juce::dontSendNotification);
        follow.onClick = [this] { proc.followHost = follow.getToggleState(); };

        addAndMakeVisible(drag);
        drag.onDrag = [this]
        {
            const auto file = proc.writeMidi();
            performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
        };

        addAndMakeVisible(connect);
        connect.setButtonText(utf("Se connecter"));
        connect.onClick = [this]
        {
            proc.phone.start();
            panel.setVisible(true);
            panel.toFront(false);
        };
        addChildComponent(panel);

        juce::Random random(7);
        for (auto& p : particles) p = { random.nextFloat(), random.nextFloat(), random.nextFloat() };

        setSize(900, 640);
        refresh();
        startTimerHz(30);
    }

    ~Editor() override { setLookAndFeel(nullptr); }

    // Correction a la souris : glisser une note de haut en bas, double-clic pour la supprimer.
    void mouseDown(const juce::MouseEvent& e) override
    {
        grabbed = noteAt(e.position);
        changed = false;
        frozenRowH = rowHeight;
        frozenBeatW = beatWidth;
        if (grabbed < 0) return;
        grabbedPitch = shown[(size_t) grabbed].target;
        const size_t i = (size_t) sources[(size_t) grabbed];
        original = proc.notes[i];
        resizing = ! proc.takeIsKick && e.position.x > boxes[(size_t) grabbed].getRight() - 8.0f;
        before = proc.notes;
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (grabbed < 0 || grabbed >= (int) sources.size() || e.getDistanceFromDragStart() < 4) return;
        const size_t i = (size_t) sources[(size_t) grabbed];
        auto& n = proc.notes[i];
        const double seconds = (float) e.getDistanceFromDragStartX() / frozenBeatW * 60.0 / proc.bpm;
        const double low = i > 0 ? proc.notes[i - 1].start + 0.02 : 0.0;
        const double high = i + 1 < proc.notes.size() ? proc.notes[i + 1].start - 0.02 : 1.0e6;
        if (resizing)
            n.end = juce::jlimit(original.start + 0.05, juce::jmax(original.start + 0.05, high), original.end + seconds);
        else
        {
            const double start = juce::jlimit(low, juce::jmax(low, high), original.start + seconds);
            n.start = start;
            n.end = start + (original.end - original.start);
            const int rows = juce::roundToInt((float) e.getDistanceFromDragStartY() / frozenRowH);
            if (rows != 0) n.manual = juce::jlimit(0, 127, grabbedPitch - rows);
        }
        changed = true;
        proc.publish();
    }
    void mouseUp(const juce::MouseEvent&) override
    {
        if (changed)   // l'etat d'avant le geste devient un pas d'annulation
        {
            const auto after = proc.notes;
            proc.notes = before;
            proc.remember();
            proc.notes = after;
        }
        changed = false;
        grabbed = -1;
        refresh();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const int i = noteAt(e.position);
        grabbed = -1;
        if (i < 0 || i >= (int) sources.size()) return;
        proc.remember();
        proc.notes.erase(proc.notes.begin() + sources[(size_t) i]);
        refresh();
    }

    void resized() override
    {
        themes.setBounds(getWidth() - 176, 12, 164, 30);
        connect.setBounds(getWidth() - 340, 12, 154, 30);
        panel.setBounds(getLocalBounds());
        for (int i = 0; i < 2; ++i) modes2[i].setBounds(220 + i * 112, 12, 108, 30);

        recordCard = { 12, 54, 160, 208 };
        notesCard = { 180, 54, 250, 208 };
        quantCard = { 438, 54, 250, 208 };
        tempoCard = { 696, 54, 192, 208 };

        record.setBounds(20, 76, 144, 144);
        listen.setBounds(22, 224, 140, 30);

        key.setBounds(250, 86, 168, 30);
        scale.setBounds(250, 122, 168, 30);
        for (int i = 0; i < 3; ++i) correction[i].setBounds(192 + i * 76, 180, 74, 30);
        follow.setBounds(186, 222, 238, 30);

        quantize.setBounds(450, 84, 226, 46);
        rhythm.setBounds(510, 140, 166, 30);
        kickGrid.setBounds(510, 140, 166, 30);
        strength.setBounds(446, 196, 232, 28);

        metronome.setBounds(704, 82, 176, 30);
        tempo.setBounds(704, 134, 176, 28);
        latency.setBounds(704, 186, 176, 26);
        calibrate.setBounds(806, 160, 74, 24);
        undo.setBounds(704, 222, 86, 30);
        redo.setBounds(794, 222, 86, 30);

        roll = { 12, 270, getWidth() - 24, 306 };
        drag.setBounds(12, 584, getWidth() - 24, 46);
    }

    void paintCard(juce::Graphics& g, juce::Rectangle<int> card, const juce::String& title)
    {
        const auto& t = skin.t();
        const auto r = card.toFloat();
        g.setColour(t.panel);
        g.fillRoundedRectangle(r, t.corner + 2.0f);
        g.setColour(t.accent.withAlpha(0.45f));
        g.drawRoundedRectangle(r, t.corner + 2.0f, 1.0f);
        g.setColour(t.accent);
        g.fillRoundedRectangle(r.getX() + 12, r.getY() + 9, 4.0f, 14.0f, 2.0f);
        g.setColour(t.text);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText(title, card.getX() + 22, card.getY() + 7, card.getWidth() - 30, 18, juce::Justification::centredLeft);
    }

    void paint(juce::Graphics& g) override
    {
        const auto& t = skin.t();
        paintBackground(g);

        g.setColour(proc.theme == 3 || proc.theme == 2 ? t.text : t.accent2);
        g.setFont(juce::Font(juce::FontOptions(28.0f, juce::Font::bold)));
        g.drawText("CHANTONNE", 16, 10, 200, 32, juce::Justification::centredLeft);

        const bool kick = proc.mode == 1;
        paintCard(g, recordCard, "PRISE");
        paintCard(g, notesCard, kick ? "KICKROLL" : "NOTES");
        paintCard(g, quantCard, "QUANTIZE");
        paintCard(g, tempoCard, "TEMPO");

        g.setColour(t.text.withAlpha(0.75f));
        g.setFont(13.0f);
        auto label = [&](const char* text, int x, int y, int w) { g.drawText(utf(text), x, y, w, 30, juce::Justification::centredLeft); };
        if (kick)
        {
            g.drawFittedText(utf("Bruits de bouche courts.\nPas de hauteur : chaque coup devient un kick (C5)."),
                             192, 90, 226, 90, juce::Justification::centred, 4);
        }
        else
        {
            label("Tonalit\xc3\xa9", 192, 86, 60);
            label("Gamme", 192, 122, 60);
            label("Justesse", 192, 153, 120);
        }
        label("Grille", 452, 140, 56);
        label("Force du calage", 452, 172, 160);
        label("BPM", 708, 109, 100);
        label("Retard micro", 708, 157, 96);

        g.setColour(t.panel);
        g.fillRoundedRectangle(roll.toFloat(), t.corner);
        g.setColour(t.accent.withAlpha(0.5f));
        g.drawRoundedRectangle(roll.toFloat(), t.corner, 1.5f);

        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(roll.reduced(2));
        if (proc.isRecording()) { if (proc.mode == 1) paintHits(g); else paintLive(g); }
        else if (shown.empty())
        {
            boxes.clear();
            g.setColour(t.text.withAlpha(0.6f));
            g.setFont(18.0f);
            g.drawText(utf(proc.recordedSeconds() > 0 ? "Aucune note d\xc3\xa9tect\xc3\xa9""e : v\xc3\xa9rifie le micro"
                                                      : "Clique sur le micro et chantonne"),
                       roll, juce::Justification::centred);
        }
        else paintNotes(g);
    }

private:
    struct Particle { float x, y, size; };
    struct View { float start, end, pitch, born; int target; };

    int noteAt(juce::Point<float> p) const
    {
        if (proc.isRecording()) return -1;
        for (size_t i = 0; i < boxes.size() && i < shown.size(); ++i)
            if (boxes[i].expanded(2.0f, 4.0f).contains(p)) return (int) i;
        return -1;
    }

    void paintBackground(juce::Graphics& g)
    {
        const auto& t = skin.t();
        const float w = (float) getWidth(), h = (float) getHeight();
        g.setGradientFill(juce::ColourGradient(t.top, 0, 0, t.bottom, 0, h, false));
        g.fillAll();

        if (proc.theme == 0)   // soleil et grille retro
        {
            const float horizon = h * 0.42f;
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffd23f), 0, horizon - 110, t.accent, 0, horizon, false));
            {
                juce::Graphics::ScopedSaveState save(g);
                for (int k = 0; k < 6; ++k)
                    g.excludeClipRegion({ 0, (int) (horizon - 50 + k * 9), (int) w, 2 + k / 2 });
                g.reduceClipRegion(0, 0, (int) w, (int) horizon);
                g.fillEllipse(w * 0.62f - 80, horizon - 80, 160, 160);
            }
            g.setColour(t.accent2.withAlpha(0.35f));
            for (int k = -10; k <= 10; ++k)
                g.drawLine(w * 0.5f + k * 28.0f, horizon, w * 0.5f + k * 150.0f, h, 1.0f);
            for (int k = 0; k < 12; ++k)
            {
                const float p = ((float) k + std::fmod(time * 0.8f, 1.0f)) / 12.0f;
                g.drawHorizontalLine((int) (horizon + p * p * (h - horizon)), 0.0f, w);
            }
        }
        else if (proc.theme == 1)   // braises
        {
            for (auto& p : particles)
            {
                const float y = 1.0f - std::fmod(p.y + time * (0.03f + p.size * 0.06f), 1.0f);
                const float x = p.x * w + std::sin(time + p.y * 20.0f) * 12.0f;
                const float r = 1.0f + p.size * 3.0f;
                g.setColour(t.accent.withAlpha(0.15f * y + 0.05f));
                g.fillEllipse(x - r * 2, y * h - r * 2, r * 4, r * 4);
                g.setColour(t.accent2.withAlpha(0.7f * y));
                g.fillEllipse(x - r * 0.5f, y * h - r * 0.5f, r, r);
            }
        }
        else if (proc.theme == 3)   // collines et bulles
        {
            juce::Path hill;
            hill.startNewSubPath(0, h);
            hill.lineTo(0, h * 0.80f);
            hill.cubicTo(w * 0.3f, h * 0.62f, w * 0.55f, h * 0.98f, w, h * 0.76f);
            hill.lineTo(w, h);
            hill.closeSubPath();
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff9be33f), 0, h * 0.7f, juce::Colour(0xff2e9b1f), 0, h, false));
            g.fillPath(hill);
            for (auto& p : particles)
            {
                const float r = 6.0f + p.size * 26.0f;
                const float y = (1.0f - std::fmod(p.y + time * (0.015f + p.size * 0.02f), 1.0f)) * (h + 80) - 40;
                const float x = p.x * w + std::sin(time * 0.6f + p.y * 30.0f) * 16.0f;
                g.setColour(juce::Colours::white.withAlpha(0.18f));
                g.fillEllipse(x - r, y - r, r * 2, r * 2);
                g.setColour(juce::Colours::white.withAlpha(0.65f));
                g.drawEllipse(x - r, y - r, r * 2, r * 2, 1.0f);
                g.fillEllipse(x - r * 0.5f, y - r * 0.6f, r * 0.45f, r * 0.3f);
            }
        }
    }

    // Pendant un KickRoll : le volume defile, les coups font des pics.
    void paintHits(juce::Graphics& g)
    {
        const auto& t = skin.t();
        const auto r = roll.toFloat().reduced(10.0f);
        const float head = r.getX() + r.getWidth() * 0.75f;
        for (size_t i = 0; i < levels.size(); ++i)
        {
            const float x = head - (float) (levels.size() - 1 - i) * 5.0f;
            const float h = juce::jlimit(2.0f, r.getHeight(), std::sqrt(levels[i]) * r.getHeight() * 1.6f);
            g.setColour(levels[i] > 0.05f ? t.accent : t.accent2.withAlpha(0.6f));
            g.fillRoundedRectangle(x, r.getCentreY() - h * 0.5f, 3.5f, h, 1.5f);
        }
    }

    // La ligne de la voix defile pendant l'enregistrement d'une melodie.
    void paintLive(juce::Graphics& g)
    {
        const auto& t = skin.t();
        float low = 48, high = 72;
        for (float p : trail) if (p >= 0) { low = juce::jmin(low, p - 3); high = juce::jmax(high, p + 3); }
        const auto r = roll.toFloat().reduced(10.0f);
        auto yOf = [&](float p) { return r.getBottom() - (p - low) / (high - low) * r.getHeight(); };

        g.setColour(t.text.withAlpha(0.08f));
        for (int p = (int) low; p <= (int) high; ++p)
            if (h2m::inScale(p, proc.key, proc.scale == 1)) g.drawHorizontalLine((int) yOf((float) p), r.getX(), r.getRight());

        const float head = r.getX() + r.getWidth() * 0.75f;
        juce::Path line;
        bool pen = false;
        for (size_t i = 0; i < trail.size(); ++i)
        {
            const float x = head - (float) (trail.size() - 1 - i) * 4.0f;
            if (trail[i] < 0) { pen = false; continue; }
            if (pen) line.lineTo(x, yOf(trail[i])); else line.startNewSubPath(x, yOf(trail[i]));
            pen = true;
        }
        g.setColour(t.accent.withAlpha(0.3f));
        g.strokePath(line, juce::PathStrokeType(10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(t.accent2);
        g.strokePath(line, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (! trail.empty() && trail.back() >= 0)
        {
            const float y = yOf(trail.back()), s = 7.0f + record.level * 40.0f;
            g.setColour(t.accent);
            g.fillEllipse(head - s, y - s, s * 2, s * 2);
            g.setColour(t.text);
            g.setFont(juce::Font(juce::FontOptions(54.0f, juce::Font::bold)));
            g.drawText(noteName(juce::roundToInt(trail.back())), roll.reduced(20, 10), juce::Justification::topRight);
        }
    }

    // Met les controles d'accord avec les reglages (au depart et apres un chargement de projet).
    void sync()
    {
        key.setSelectedId(proc.key + 1, juce::dontSendNotification);
        scale.setSelectedId(proc.scale + 1, juce::dontSendNotification);
        rhythm.setSelectedId(proc.rhythm + 1, juce::dontSendNotification);
        kickGrid.setSelectedId(proc.kickGrid + 1, juce::dontSendNotification);
        themes.setSelectedId(proc.theme + 1, juce::dontSendNotification);
        strength.setValue(proc.strength * 100.0, juce::dontSendNotification);
        tempo.setValue(proc.userBpm > 0 ? proc.userBpm : 39, juce::dontSendNotification);
        latency.setValue(proc.latencyMs, juce::dontSendNotification);
        metronome.setToggleState(proc.metronome, juce::dontSendNotification);
        tempo.updateText();
        latency.updateText();
        follow.setToggleState(proc.followHost, juce::dontSendNotification);
        seen = proc.revision;
    }

    static juce::String noteName(int midi)
    {
        static const char* names[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        return utf(names[((midi % 12) + 12) % 12]);
    }

    void paintNotes(juce::Graphics& g)
    {
        const auto& t = skin.t();
        auto area = roll.toFloat().reduced(8.0f);
        const float ruler = area.getY();
        area.removeFromTop(18.0f);
        area.removeFromBottom(18.0f);
        const float keys = area.getX();
        area.removeFromLeft(44.0f);
        const auto r = area;
        int low = 127, high = 0;
        float total = 4.0f;
        for (auto& v : shown) { low = juce::jmin(low, v.target); high = juce::jmax(high, v.target); total = juce::jmax(total, v.end); }
        float rowH = juce::jmin(26.0f, r.getHeight() / (float) (high - low + 3));
        float middle = (float) (high + low) * 0.5f;
        // Pendant qu'on tire une note, l'echelle ne bouge pas.
        if (grabbed >= 0) { rowH = frozenRowH; middle = frozenMiddle; }
        rowHeight = rowH;
        frozenMiddle = middle;
        boxes.clear();
        float beatW = r.getWidth() / total;
        if (grabbed >= 0) beatW = frozenBeatW;
        beatWidth = beatW;

        // touches et lignes horizontales
        const int top = (int) std::ceil(middle + r.getHeight() * 0.5f / rowH), bottom = (int) std::floor(middle - r.getHeight() * 0.5f / rowH);
        for (int p = bottom; p <= top; ++p)
        {
            const float y = r.getCentreY() - ((float) p - middle) * rowH - rowH * 0.5f;
            if (y < r.getY() - 1 || y + rowH > r.getBottom() + 1) continue;
            const int n = ((p % 12) + 12) % 12;
            const bool black = n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
            if (black) { g.setColour(t.text.withAlpha(0.05f)); g.fillRect(r.getX(), y, r.getWidth(), rowH); }
            g.setColour(black ? juce::Colour(0xff25252b) : juce::Colour(0xffe9e9ee));
            g.fillRect(keys, y, 38.0f, rowH - 1.0f);
            if (rowH >= 11 && ! proc.takeIsKick)
            {
                g.setColour(black ? juce::Colours::white : juce::Colour(0xff25252b));
                g.setFont(juce::jmin(11.0f, rowH - 2.0f));
                g.drawText(noteName(p), juce::Rectangle<float>(keys + 2, y, 34.0f, rowH - 1.0f), juce::Justification::centredRight);
            }
        }
        // grille : pas de quantize, temps, mesures
        double step = proc.quantize ? proc.grid() : 1.0;
        while (step * beatW < 6.0f) step *= 2.0;
        g.setColour(t.text.withAlpha(0.07f));
        for (double b = 0; b <= total + 0.001; b += step) g.fillRect(r.getX() + (float) b * beatW, r.getY(), 1.0f, r.getHeight());
        for (int b = 0; b <= (int) total; ++b)
        {
            const bool bar = b % 4 == 0;
            const float x = r.getX() + (float) b * beatW;
            g.setColour(t.text.withAlpha(bar ? 0.45f : 0.2f));
            g.fillRect(x, r.getY(), 1.0f, r.getHeight());
            if (bar)
            {
                g.setColour(t.text.withAlpha(0.8f));
                g.setFont(12.0f);
                g.drawText(juce::String(b / 4 + 1), (int) x + 3, (int) ruler, 30, 16, juce::Justification::centredLeft);
            }
        }

        const double head = proc.playBeat.load();
        for (auto& v : shown)
        {
            const float grow = juce::jlimit(0.0f, 1.0f, v.born);
            const bool playing = head >= v.start && head < v.end;
            juce::Rectangle<float> n(r.getX() + v.start * beatW, r.getCentreY() - (v.pitch - middle) * rowH - rowH * 0.5f,
                                     juce::jmax(3.0f, (v.end - v.start) * beatW - 2.0f) * grow, rowH - 1.0f);
            boxes.push_back(n);
            if (playing)
            {
                g.setColour(t.accent2.withAlpha(0.35f));
                g.fillRoundedRectangle(n.expanded(6.0f), t.corner);
            }
            skin.pill(g, n, playing ? t.accent2 : t.accent);
            if (n.getWidth() > 28 && rowH > 11)
            {
                g.setColour(juce::Colours::white);
                g.setFont(juce::jmin(13.0f, rowH - 2.0f));
                g.drawText(proc.takeIsKick ? juce::String() : noteName(v.target), n, juce::Justification::centred);
            }
        }
        g.setColour(t.text.withAlpha(0.55f));
        g.setFont(12.0f);
        juce::String info = utf("Glisse une note (ou son bord droit), double-clic pour supprimer");
        if (! proc.takeIsKick && proc.key == 12)
        {
            int k = 0;
            bool minor = false;
            proc.detectedKey(k, minor);
            info = "Ton : " + noteName(k) + (minor ? " mineur" : " majeur") + "   |   " + info;
        }
        g.drawText(info,
                   roll.reduced(12, 6), juce::Justification::bottomRight);
        if (head >= 0)
        {
            g.setColour(t.text);
            g.fillRect(r.getX() + (float) head * beatW, r.getY(), 2.0f, r.getHeight());
        }
    }

    // Les notes affichees glissent vers leur nouvelle place.
    void animateNotes()
    {
        const auto events = proc.events();
        sources.clear();
        for (auto& ev : events) sources.push_back(ev.source);
        if (events.size() != shown.size())
        {
            shown.clear();
            for (size_t i = 0; i < events.size(); ++i)
                shown.push_back({ (float) events[i].start, (float) events[i].end, (float) events[i].pitch,
                                  -0.12f * (float) i, events[i].pitch });
        }
        for (size_t i = 0; i < shown.size(); ++i)
        {
            auto& v = shown[i];
            v.start += ((float) events[i].start - v.start) * 0.3f;
            v.end += ((float) events[i].end - v.end) * 0.3f;
            v.pitch += ((float) events[i].pitch - v.pitch) * 0.3f;
            v.target = events[i].pitch;
            v.born = juce::jmin(1.0f, v.born + 0.14f);
        }
    }

    void refresh()
    {
        proc.publish();
        record.active = proc.isRecording();
        for (int i = 0; i < 2; ++i) modes2[i].setToggleState(proc.mode == i, juce::dontSendNotification);
        const bool kick = proc.mode == 1;
        key.setVisible(! kick); scale.setVisible(! kick); rhythm.setVisible(! kick);
        for (auto& c : correction) c.setVisible(! kick);
        kickGrid.setVisible(kick);
        rhythm.setVisible(! kick);
        quantize.setButtonText(proc.quantize ? "QUANTIZE : ON" : "QUANTIZE : OFF");
        quantize.setToggleState(proc.quantize, juce::dontSendNotification);
        strength.setEnabled(proc.quantize);
        scale.setEnabled(proc.key < 12);
        for (int i = 0; i < 3; ++i) correction[i].setToggleState(proc.correction == i, juce::dontSendNotification);
        const bool has = ! proc.isRecording() && ! proc.notes.empty();
        listen.setEnabled(has);
        listen.setButtonText(utf(proc.isPreviewing() ? "\xe2\x96\xa0  Arr\xc3\xaater" : "\xe2\x96\xb6  \xc3\x89""couter"));
        listen.setToggleState(proc.isPreviewing(), juce::dontSendNotification);
        drag.ready = has;
        repaint();
    }

    void timerCallback() override
    {
        time += 1.0f / 30.0f;
        record.time = drag.time = time;
        record.level += (proc.micLevel.load() - record.level) * 0.4f;
        if (proc.isRecording())
        {
            levels.push_back(proc.micLevel);
            if (levels.size() > 130) levels.erase(levels.begin());
            trail.push_back(proc.livePitch());
            if (trail.size() > 140) trail.erase(trail.begin());
        }
        animateNotes();
        const bool has = ! proc.isRecording() && ! proc.notes.empty();
        listen.setButtonText(utf(proc.isPreviewing() ? "\xe2\x96\xa0  Arr\xc3\xaater" : "\xe2\x96\xb6  \xc3\x89""couter"));
        listen.setToggleState(proc.isPreviewing(), juce::dontSendNotification);
        drag.ready = has;
        listen.setEnabled(has);   // aussi apres une prise recue du telephone
        undo.setEnabled(! proc.undoStack.empty() && ! proc.isRecording());
        redo.setEnabled(! proc.redoStack.empty() && ! proc.isRecording());
        if (seen != proc.revision) { sync(); refresh(); }
        record.count = proc.countIn;
        record.repaint();
        drag.repaint();
        if (panel.isVisible()) panel.repaint();
        repaint();
    }

    Processor& proc;
    Skin skin;
    RecordButton record { skin };
    DragZone drag { skin };
    juce::ComboBox key, scale, rhythm, themes;
    juce::TextButton correction[3], listen, connect, modes2[2], undo, redo, quantize, calibrate;
    juce::ComboBox kickGrid;
    juce::ToggleButton metronome;
    juce::Slider tempo, latency;
    std::vector<float> levels;
    std::vector<int> sources;
    std::vector<h2m::Note> before;
    h2m::Note original { 0, 0, 0, 0 };
    bool resizing = false, changed = false;
    float beatWidth = 40.0f, frozenBeatW = 40.0f;
    int seen = 0;
    ConnectPanel panel { proc, skin };
    juce::Slider strength;
    juce::ToggleButton follow;
    juce::Rectangle<int> roll, recordCard, notesCard, quantCard, tempoCard;
    std::vector<View> shown;
    std::vector<float> trail;
    std::vector<juce::Rectangle<float>> boxes;
    int grabbed = -1, grabbedPitch = 60;
    float rowHeight = 20.0f, frozenRowH = 20.0f, frozenMiddle = 60.0f;
    Particle particles[34] {};
    float time = 0.0f;
};
