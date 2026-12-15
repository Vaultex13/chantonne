// Interface de Chantonne. Incluse par Plugin.cpp apres la classe Processor.
#pragma once

struct Theme
{
    const char* name;
    juce::Colour top, bottom, panel, screen, accent, accent2, text;
    float corner;
};

inline const Theme& themeAt(int i)
{
    static const Theme themes[] = {
        { "Synthwave",     juce::Colour(0xff14052e), juce::Colour(0xff451054), juce::Colour(0xee170730), juce::Colour(0xf20b0318),
          juce::Colour(0xffff2fa8), juce::Colour(0xff23e6ff), juce::Colours::white, 8.0f },
        { "Dark",          juce::Colour(0xff0a0a0b), juce::Colour(0xff17070a), juce::Colour(0xf2141416), juce::Colour(0xff080809),
          juce::Colour(0xffe0182d), juce::Colour(0xffff6a4d), juce::Colour(0xfff0e6e6), 4.0f },
        { "\xc3\x89pur\xc3\xa9", juce::Colour(0xfff4f3ef), juce::Colour(0xffe7e5df), juce::Colour(0xffffffff), juce::Colour(0xfffbfbfc),
          juce::Colour(0xff33333a), juce::Colour(0xff5b7cfa), juce::Colour(0xff232327), 10.0f },
        { "Frutiger Aero", juce::Colour(0xff3fa9f5), juce::Colour(0xffd4f4ff), juce::Colour(0xd8f4fcff), juce::Colour(0xe8ffffff),
          juce::Colour(0xff0f93d6), juce::Colour(0xff4cb51e), juce::Colour(0xff063b5c), 14.0f },
        { "Studio",        juce::Colour(0xff0b0b16), juce::Colour(0xff1b0f45), juce::Colour(0xff12142a), juce::Colour(0xff070812),
          juce::Colour(0xff8b5cff), juce::Colour(0xff6fd6ff), juce::Colour(0xffe9eaf6), 6.0f },
    };
    return themes[juce::jlimit(0, 4, i)];
}

inline juce::String utf(const char* s) { return juce::String::fromUTF8(s); }
inline juce::Font fontOf(float size, bool bold = false, float spacing = 0.0f)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor(spacing);
}

// Aspect des boutons, menus et potards selon le theme.
struct Skin : juce::LookAndFeel_V4
{
    int index = 4;
    const Theme& t() const { return themeAt(index); }

    void apply(int i)
    {
        index = i;
        setColour(juce::ComboBox::textColourId, t().text);
        setColour(juce::PopupMenu::backgroundColourId, t().panel.withAlpha(1.0f));
        setColour(juce::PopupMenu::textColourId, t().text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, t().accent);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxTextColourId, t().text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ToggleButton::textColourId, t().text);
    }

    void pill(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool lit = false) const
    {
        const float corner = juce::jmin(t().corner, r.getHeight() * 0.5f);
        if (lit)   // halo
            for (int k = 3; k > 0; --k)
            {
                g.setColour(t().accent.withAlpha(0.07f * (float) (4 - k)));
                g.drawRoundedRectangle(r.expanded((float) k), corner + (float) k, 1.5f);
            }
        g.setGradientFill(juce::ColourGradient(c.brighter(index == 2 ? 0.02f : 0.12f), 0, r.getY(), c, 0, r.getBottom(), false));
        g.fillRoundedRectangle(r, corner);
        if (index == 3)
        {
            g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.7f), 0, r.getY(),
                                                   juce::Colours::white.withAlpha(0.05f), 0, r.getCentreY(), false));
            g.fillRoundedRectangle(r.reduced(2.0f).withHeight(r.getHeight() * 0.48f), corner);
        }
        g.setColour(lit ? t().accent.brighter(0.4f) : t().text.withAlpha(0.12f));
        g.drawRoundedRectangle(r, corner, 1.0f);
    }

    juce::Colour button() const { return t().panel.withAlpha(1.0f).interpolatedWith(t().text, 0.07f); }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool) override
    {
        auto c = b.getToggleState() ? t().accent : button();
        if (over && b.isEnabled()) c = c.interpolatedWith(t().accent2, 0.22f);
        pill(g, b.getLocalBounds().toFloat().reduced(3.0f), c, b.getToggleState());
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour((b.getToggleState() ? juce::Colours::white : t().text).withAlpha(b.isEnabled() ? 1.0f : 0.3f));
        g.setFont(fontOf(12.0f, true, 0.08f));
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool, bool) override   // interrupteur
    {
        const bool on = b.getToggleState();
        auto r = juce::Rectangle<float>(2.0f, (float) b.getHeight() * 0.5f - 8.0f, 30.0f, 16.0f);
        g.setColour(on ? t().accent : t().text.withAlpha(0.2f));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(juce::Colours::white);
        g.fillEllipse(on ? r.getRight() - 14.0f : r.getX() + 2.0f, r.getY() + 2.0f, 12.0f, 12.0f);
        g.setColour(t().text.withAlpha(0.85f));
        g.setFont(fontOf(12.0f, true, 0.05f));
        g.drawText(b.getButtonText(), 40, 0, b.getWidth() - 40, b.getHeight(), juce::Justification::centredLeft);
    }
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        pill(g, juce::Rectangle<int>(w, h).toFloat().reduced(2.0f), button());
        juce::Path arrow;
        arrow.startNewSubPath(w - 18.0f, h * 0.43f);
        arrow.lineTo(w - 13.5f, h * 0.58f);
        arrow.lineTo(w - 9.0f, h * 0.43f);
        g.setColour(t().accent2);
        g.strokePath(arrow, juce::PathStrokeType(1.8f));
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return fontOf(13.0f, true); }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float from, float to, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(3.0f);
        const float radius = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float angle = from + pos * (to - from), alpha = s.isEnabled() ? 1.0f : 0.3f;
        juce::Path track, value;
        track.addCentredArc(c.x, c.y, radius - 2, radius - 2, 0, from, to, true);
        value.addCentredArc(c.x, c.y, radius - 2, radius - 2, 0, from, angle, true);
        const juce::PathStrokeType thick(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour(t().text.withAlpha(0.14f));
        g.strokePath(track, thick);
        g.setColour(t().accent.withAlpha(0.25f * alpha));
        g.strokePath(value, juce::PathStrokeType(8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(t().accent2.withAlpha(alpha));
        g.strokePath(value, thick);
        const float cap = radius - 8.0f;
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.fillEllipse(c.x - cap, c.y - cap + 3, cap * 2, cap * 2);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a4e66), c.x, c.y - cap, juce::Colour(0xff15161f), c.x, c.y + cap, false));
        g.fillEllipse(c.x - cap, c.y - cap, cap * 2, cap * 2);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawEllipse(c.x - cap, c.y - cap, cap * 2, cap * 2, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(alpha));
        g.drawLine({ c.getPointOnCircumference(cap * 0.45f, angle), c.getPointOnCircumference(cap - 2.0f, angle) }, 2.2f);
    }
};

// Orbe d'enregistrement : un anneau qui suit la voix.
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
        const float r = (float) getWidth() * 0.27f * (down ? 0.95f : over ? 1.04f : 1.0f);
        auto circle = [&](float s) { return juce::Rectangle<float>(2 * s, 2 * s).withCentre(c); };
        g.setGradientFill(juce::ColourGradient(t.accent.withAlpha(0.35f + juce::jmin(0.4f, level * 2.0f)), c.x, c.y,
                                               t.accent.withAlpha(0.0f), c.x + r * 1.8f, c.y, true));
        g.fillEllipse(circle(r * 1.8f));
        for (int i = 0; i < 72; ++i)   // rayons autour de l'anneau
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 72.0f;
            const float wobble = 0.5f + 0.5f * std::sin(a * 5.0f + time * 3.0f) * std::sin(a * 3.0f - time * 2.0f);
            const float len = 3.0f + wobble * (active ? 4.0f + juce::jmin(1.0f, level * 6.0f) * r * 0.55f : 4.0f);
            g.setColour(t.accent2.withAlpha(active ? 0.8f : 0.35f));
            g.drawLine({ c.getPointOnCircumference(r + 6.0f, a), c.getPointOnCircumference(r + 6.0f + len, a) }, 1.6f);
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff262942), c.x, c.y - r, juce::Colour(0xff0a0b14), c.x, c.y + r, false));
        g.fillEllipse(circle(r));
        g.setColour(active ? t.accent2 : t.accent);
        g.drawEllipse(circle(r), 2.5f);
        g.setColour(juce::Colours::white);
        if (count > 0) { g.setFont(fontOf(r, true)); g.drawText(juce::String(count), circle(r), juce::Justification::centred); }
        else if (active) g.fillRoundedRectangle(circle(r * 0.34f), 4.0f);
        else
        {
            g.fillRoundedRectangle(c.x - r * 0.16f, c.y - r * 0.50f, r * 0.32f, r * 0.64f, r * 0.16f);
            juce::Path arc;
            arc.addCentredArc(c.x, c.y - r * 0.10f, r * 0.33f, r * 0.39f, 0, juce::MathConstants<float>::halfPi,
                              juce::MathConstants<float>::pi * 1.5f, true);
            g.strokePath(arc, juce::PathStrokeType(r * 0.08f));
            g.fillRect(c.x - r * 0.04f, c.y + r * 0.29f, r * 0.08f, r * 0.19f);
            g.fillRect(c.x - r * 0.19f, c.y + r * 0.45f, r * 0.38f, r * 0.08f);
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
        skin.pill(g, r, ready ? t.accent : skin.button(), ready);
        if (ready)
        {
            g.setColour(juce::Colours::white.withAlpha(0.35f + 0.35f * std::sin(time * 3.0f)));
            g.drawRoundedRectangle(r.reduced(3.0f), juce::jmin(t.corner, 18.0f), 2.0f);
        }
        g.setColour(ready ? juce::Colours::white
                          : t.text.withAlpha(0.4f));
        g.setFont(fontOf(14.0f, true, 0.12f));
        g.drawText(utf("GLISSER LE MIDI VERS FL STUDIO  \xe2\x86\x92"), getLocalBounds(), juce::Justification::centred);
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
        g.setFont(fontOf(22.0f, true));
        g.drawText(utf("Se connecter au t\xc3\xa9l\xc3\xa9phone"), 0, 16, getWidth(), 30, juce::Justification::centred);

        const auto ips = PhoneServer::addresses();
        if (! proc.phone.running() || ips.isEmpty())
        {
            g.setFont(fontOf(16.0f));
            g.drawText(utf("Pas de r\xc3\xa9seau : v\xc3\xa9rifie le Wi-Fi puis rouvre ce panneau"),
                       getLocalBounds(), juce::Justification::centred);
            return;
        }
        const auto ip = ips[address % ips.size()];
        const int half = getWidth() / 2;
        g.setFont(fontOf(17.0f, true));
        g.drawText(utf("Page web (iPhone et Android)"), 0, 62, half + 90, 24, juce::Justification::centred);
        drawQr(g, proc.phone.webUrl(ip), { (half + 90 - 320) / 2, 94, 320, 320 });
        g.setColour(t.text.withAlpha(0.7f));
        g.setFont(fontOf(14.0f));
        g.drawText(utf("Secours : appli Android"), half + 90, 110, half - 100, 20, juce::Justification::centred);
        drawQr(g, proc.phone.downloadUrl, { half + 90 + (half - 100 - 130) / 2, 138, 130, 130 });
        drawQr(g, proc.phone.pairUrl(ip), { half + 90 + (half - 100 - 130) / 2, 274, 130, 130 });
        g.setColour(t.text.withAlpha(0.7f));
        g.drawText(utf("a. installer"), half + 90, 252, half - 100, 18, juce::Justification::centred);
        g.drawText(utf("b. associer"), half + 90, 406, half - 100, 18, juce::Justification::centred);
        g.setColour(t.text);
        g.setFont(fontOf(14.0f));
        g.drawText(utf("M\xc3\xaame Wi-Fi pour le t\xc3\xa9l\xc3\xa9phone et le PC.  Adresse : ") + ip,
                   0, 430, getWidth(), 22, juce::Justification::centred);
        g.drawText(utf(proc.phoneTakes > 0 ? "\xe2\x9c\x93 Prise re\xc3\xa7ue ! Ferme ce panneau pour la voir"
                                           : "En attente d'une prise..."),
                   0, 456, getWidth(), 22, juce::Justification::centred);
    }
};

class View : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit View(Processor& owner) : proc(owner)
    {
        skin.apply(proc.theme);
        setLookAndFeel(&skin);

        addAndMakeVisible(record);
        record.onClick = [this]
        {
            if (proc.isRecording()) { proc.stopRecording(); levels.clear(); }
            else { proc.startRecording(); trail.clear(); levels.clear(); }
            shown.clear();
            refresh();
        };

        const char* noteNames[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        for (int i = 0; i < 12; ++i) key.addItem(utf(noteNames[i]), i + 1);
        key.addItem("Auto", 13);
        scale.addItemList({ "Majeur", "Mineur" }, 1);
        const juce::StringArray snaps { "1/6 step", "1/4 step", "1/3 step", "1/2 step", "Step",
                                        "1/6 beat", "1/4 beat", "1/3 beat", "1/2 beat", "Beat", "Bar" };
        rhythm.addItemList(snaps, 1);
        kickGrid.addItemList(snaps, 1);
        for (int i = 0; i < 5; ++i) themes.addItem(utf(themeAt(i).name), i + 1);

        auto combo = [this](juce::ComboBox& box, int& value)
        {
            addAndMakeVisible(box);
            box.onChange = [this, &box, &value]
            { value = box.getSelectedId() - 1; skin.apply(proc.theme); sendLookAndFeelChange(); refresh(); };
        };
        combo(key, proc.key); combo(scale, proc.scale); combo(rhythm, proc.rhythm);
        combo(kickGrid, proc.kickGrid); combo(themes, proc.theme);

        auto button = [this](juce::TextButton& b, const char* text, std::function<void()> action)
        {
            b.setButtonText(utf(text));
            addAndMakeVisible(b);
            b.onClick = std::move(action);
        };
        button(modes2[0], "M\xc3\x89LODIE", [this] { proc.mode = 0; refresh(); });
        button(modes2[1], "KICKROLL", [this] { proc.mode = 1; refresh(); });
        const char* names[] = { "OFF", "MEDIUM", "HARD" };
        for (int i = 0; i < 3; ++i) button(correction[i], names[i], [this, i] { proc.correction = i; refresh(); });
        button(undo, "ANNULER", [this] { proc.undo(); refresh(); });
        button(redo, "R\xc3\x89TABLIR", [this] { proc.redo(); refresh(); });
        button(listen, "\xe2\x96\xb6  \xc3\x89""COUTER", [this] { proc.togglePreview(); refresh(); });
        button(quantize, "QUANTIZE", [this] { proc.quantize = ! proc.quantize; refresh(); });
        button(connect, "T\xc3\x89L\xc3\x89PHONE", [this] { proc.phone.start(); panel.setVisible(true); panel.toFront(false); });
        button(calibrate, "CALIBRER", [this]
        {
            const double ms = h2m::measureLatency(proc.notes, proc.bpm);
            if (ms >= 0 && proc.offsetBeats >= 0) { proc.latencyMs = std::round(ms); sync(); refresh(); }
            else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Calibrer",
                utf("Active le m\xc3\xa9tronome, enregistre un son court sur chaque clic (au moins 4), puis appuie sur Calibrer."), "OK", this);
        });

        auto toggle = [this](juce::ToggleButton& b, const char* text, std::function<void()> action)
        {
            b.setButtonText(utf(text));
            addAndMakeVisible(b);
            b.onClick = std::move(action);
        };
        toggle(metronome, "M\xc3\x89TRONOME", [this] { proc.metronome = metronome.getToggleState(); });
        toggle(follow, "SUIVRE PLAY DE FL", [this] { proc.followHost = follow.getToggleState(); });

        auto knob = [this](juce::Slider& s, double lo, double hi, std::function<juce::String(double)> show)
        {
            addAndMakeVisible(s);
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
            s.setRange(lo, hi, 1);
            s.textFromValueFunction = std::move(show);
            s.valueFromTextFunction = [](const juce::String& text) { return text.retainCharacters("0123456789").getDoubleValue(); };
        };
        knob(strength, 0, 100, [](double v) { return juce::String((int) v) + " %"; });
        knob(tempo, 39, 260, [](double v) { return v < 40 ? juce::String("Projet") : juce::String((int) v); });
        knob(latency, 0, 200, [](double v) { return juce::String((int) v) + " ms"; });
        strength.onValueChange = [this] { proc.strength = strength.getValue() / 100.0; refresh(); };
        tempo.onValueChange = [this] { proc.userBpm = tempo.getValue() < 40 ? 0.0 : tempo.getValue(); };
        latency.onValueChange = [this] { proc.latencyMs = latency.getValue(); refresh(); };

        addAndMakeVisible(drag);
        drag.onDrag = [this]
        {
            const auto file = proc.writeMidi();
            performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
        };
        addChildComponent(panel);

        juce::Random random(7);
        for (auto& p : particles) p = { random.nextFloat(), random.nextFloat(), random.nextFloat() };

        setSize(1000, 680);
        sync();
        refresh();
        startTimerHz(30);
    }

    ~View() override { setLookAndFeel(nullptr); }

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
        panel.setBounds(getLocalBounds());
        // en-tete
        for (int i = 0; i < 2; ++i) modes2[i].setBounds(214 + i * 104, 11, 104, 34);
        undo.setBounds(440, 11, 90, 34);
        redo.setBounds(530, 11, 90, 34);
        connect.setBounds(700, 11, 124, 34);
        themes.setBounds(830, 11, 158, 34);
        // barre d'outils
        listen.setBounds(12, 60, 130, 36);
        follow.setBounds(154, 62, 184, 32);
        key.setBounds(776, 60, 94, 36);
        scale.setBounds(874, 60, 114, 36);
        // orbe et ecran
        record.setBounds(14, 140, 176, 176);
        screen = { 202, 104, getWidth() - 214, 376 };
        roll = screen.withTrimmedTop(58);
        // modules
        noteCard = { 12, 490, 316, 128 };
        quantCard = { 336, 490, 316, 128 };
        tempoCard = { 660, 490, 328, 128 };
        for (int i = 0; i < 3; ++i) correction[i].setBounds(22 + i * 99, 528, 98, 38);
        quantize.setBounds(346, 524, 190, 42);
        rhythm.setBounds(346, 570, 190, 36);
        kickGrid.setBounds(346, 570, 190, 36);
        strength.setBounds(554, 510, 84, 86);
        metronome.setBounds(672, 526, 140, 30);
        calibrate.setBounds(672, 564, 130, 34);
        tempo.setBounds(816, 510, 80, 86);
        latency.setBounds(900, 510, 80, 86);
        drag.setBounds(12, 626, getWidth() - 24, 46);
    }

    void paintCard(juce::Graphics& g, juce::Rectangle<int> card, const juce::String& title)
    {
        const auto& t = skin.t();
        const auto r = card.toFloat();
        g.setColour(juce::Colours::black.withAlpha(0.25f));
        g.fillRoundedRectangle(r.translated(0, 3), t.corner + 2);
        g.setColour(t.panel);
        g.fillRoundedRectangle(r, t.corner + 2);
        g.setColour(t.accent.withAlpha(0.22f));
        g.fillRoundedRectangle(r.withHeight(26.0f), t.corner + 2);
        g.setColour(t.text.withAlpha(0.14f));
        g.drawRoundedRectangle(r, t.corner + 2, 1.0f);
        g.setColour(t.text);
        g.setFont(fontOf(11.5f, true, 0.18f));
        g.drawText(title, card.getX() + 12, card.getY() + 4, card.getWidth() - 20, 18, juce::Justification::centredLeft);
    }

    void paint(juce::Graphics& g) override
    {
        const auto& t = skin.t();
        paintBackground(g);
        if (proc.theme == 4)   // lueur lente derriere l'interface
        {
            const float x = (float) getWidth() * (0.5f + 0.3f * std::sin(time * 0.25f));
            g.setGradientFill(juce::ColourGradient(t.accent.withAlpha(0.22f), x, (float) getHeight(),
                                                   t.accent.withAlpha(0.0f), x + 420.0f, (float) getHeight() - 250.0f, true));
            g.fillAll();
        }
        g.setColour(t.panel);
        g.fillRect(0, 0, getWidth(), 56);
        g.setColour(t.accent.withAlpha(0.5f));
        g.fillRect(0, 55, getWidth(), 1);

        // logo
        g.setColour(t.accent);
        for (int i = 0; i < 5; ++i)
        {
            const float h = 6.0f + 16.0f * std::abs(std::sin((float) i * 1.3f + time * 2.0f));
            g.fillRoundedRectangle(16.0f + (float) i * 6.0f, 28.0f - h * 0.5f, 3.5f, h, 1.7f);
        }
        g.setColour(t.text);
        g.setFont(fontOf(21.0f, true, 0.14f));
        g.drawText("CHANTONNE", 52, 14, 160, 28, juce::Justification::centredLeft);

        const bool kick = proc.mode == 1;
        g.setColour(t.text.withAlpha(0.6f));
        g.setFont(fontOf(11.0f, true, 0.12f));
        if (! kick) g.drawText(utf("TONALIT\xc3\x89"), 664, 60, 102, 36, juce::Justification::centredRight);

        // colonne de gauche : orbe, etat, niveau
        g.setColour(t.panel);
        g.fillRoundedRectangle(12, 104, 180, 376, t.corner + 2);
        g.setColour(t.text);
        g.setFont(fontOf(13.0f, true, 0.14f));
        const char* state = proc.isRecording() ? (proc.countIn > 0 ? "D\xc3\x89""COMPTE" : "J'\xc3\x89""COUTE") : "CHANTE";
        g.drawText(utf(state), 12, 322, 180, 20, juce::Justification::centred);
        g.setColour(t.text.withAlpha(0.55f));
        g.setFont(fontOf(12.0f));
        g.drawFittedText(utf(kick ? "Bruits de bouche courts : chaque coup devient un kick."
                                  : "Fredonne ta m\xc3\xa9lodie, note par note."), 24, 346, 156, 48, juce::Justification::centred, 3);
        g.drawText("MICRO", 12, 410, 180, 16, juce::Justification::centred);
        const float db = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(record.level) + 48.0f) / 48.0f);
        for (int i = 0; i < 20; ++i)
        {
            g.setColour((float) i / 20.0f < db ? (i > 16 ? juce::Colour(0xffff5470) : t.accent2) : t.text.withAlpha(0.12f));
            g.fillRoundedRectangle(32.0f + (float) i * 7.0f, 434.0f, 5.0f, 14.0f, 1.5f);
        }

        // ecran central
        g.setColour(t.screen);
        g.fillRoundedRectangle(screen.toFloat(), t.corner + 2);
        {
            juce::Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(screen.reduced(2));
            paintWave(g);
            if (proc.isRecording()) { if (kick) paintHits(g); else paintLive(g); }
            else if (shown.empty())
            {
                boxes.clear();
                g.setColour(t.text.withAlpha(0.55f));
                g.setFont(fontOf(17.0f, true, 0.06f));
                g.drawText(utf(proc.recordedSeconds() > 0 ? "Aucune note d\xc3\xa9tect\xc3\xa9""e : v\xc3\xa9rifie le micro"
                                                          : "Clique sur l'orbe et chantonne"), roll, juce::Justification::centred);
            }
            else paintNotes(g);
        }
        g.setColour(t.text.withAlpha(0.16f));
        g.drawRoundedRectangle(screen.toFloat(), t.corner + 2, 1.0f);

        paintCard(g, noteCard, kick ? "KICKROLL" : "JUSTESSE");
        paintCard(g, quantCard, "QUANTIZE");
        paintCard(g, tempoCard, "TEMPO");
        g.setColour(t.text.withAlpha(0.6f));
        g.setFont(fontOf(12.0f));
        if (kick)
            g.drawFittedText(utf("Pas de hauteur ici : seul le rythme compte. Les kicks sortent sur C5."),
                             24, 524, 292, 80, juce::Justification::centred, 3);
        else
        {
            const char* help[] = { "Note chromatique la plus proche", "Rattrape les notes un peu fausses", "Tout est ramen\xc3\xa9 dans la gamme" };
            g.drawText(utf(help[juce::jlimit(0, 2, proc.correction)]), 22, 576, 296, 24, juce::Justification::centred);
        }
        g.setFont(fontOf(10.5f, true, 0.14f));
        g.drawText("FORCE", 554, 596, 84, 16, juce::Justification::centred);
        g.drawText("BPM", 816, 596, 80, 16, juce::Justification::centred);
        g.drawText("RETARD", 900, 596, 80, 16, juce::Justification::centred);
    }

private:
    struct Particle { float x, y, size; };
    struct View_ { float start, end, pitch, born; int target; };

    // Forme d'onde de la prise, alignee sur les temps du piano roll.
    void paintWave(juce::Graphics& g)
    {
        const auto& t = skin.t();
        const auto area = screen.withHeight(56).reduced(8, 5).toFloat();
        g.setColour(t.text.withAlpha(0.1f));
        g.fillRect((float) screen.getX(), (float) screen.getY() + 57.0f, (float) screen.getWidth(), 1.0f);
        if (proc.wave.empty() || proc.notes.empty() || proc.isRecording())
        {
            g.setColour(t.accent2.withAlpha(0.35f));
            g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
            return;
        }
        const double perSec = proc.bpm / 60.0;
        const double shift = proc.offsetBeats >= 0 ? proc.offsetBeats - proc.latencyMs / 1000.0 * perSec
                                                   : -proc.notes.front().start * perSec;
        float loud = 0.001f;
        for (float v : proc.wave) loud = juce::jmax(loud, v);
        const float left = area.getX() + 44.0f;
        for (size_t i = 0; i < proc.wave.size(); ++i)
        {
            const double beat = (double) i / (double) proc.wave.size() * proc.waveSeconds * perSec + shift;
            const float x = left + (float) beat * beatWidth;
            if (x < left - 1 || x > area.getRight()) continue;
            const float h = juce::jmax(1.0f, proc.wave[i] / loud * area.getHeight());
            g.setColour(t.accent2.interpolatedWith(t.accent, proc.wave[i] / loud).withAlpha(0.85f));
            g.fillRect(x, area.getCentreY() - h * 0.5f, 1.4f, h);
        }
    }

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
            const float horizon = h * 0.62f;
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
            g.setFont(fontOf(54.0f, true));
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
        skin.apply(proc.theme);
        sendLookAndFeelChange();
        strength.setValue(proc.strength * 100.0, juce::dontSendNotification);
        tempo.setValue(proc.userBpm > 0 ? proc.userBpm : 39, juce::dontSendNotification);
        latency.setValue(proc.latencyMs, juce::dontSendNotification);
        metronome.setToggleState(proc.metronome, juce::dontSendNotification);
        follow.setToggleState(proc.followHost, juce::dontSendNotification);
        for (auto* s : { &strength, &tempo, &latency }) s->updateText();
        seen = proc.revision;
    }

    static juce::String noteName(int midi)
    {
        static const char* names[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        return utf(names[((midi % 12) + 12) % 12]);
    }
    static juce::String fullName(int midi) { return noteName(midi) + juce::String(midi / 12); }   // octaves comme dans FL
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
                g.setFont(fontOf(juce::jmin(11.0f, rowH - 2.0f)));
                g.drawText(n == 0 ? fullName(p) : noteName(p), juce::Rectangle<float>(keys + 2, y, 34.0f, rowH - 1.0f), juce::Justification::centredRight);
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
                g.setFont(fontOf(12.0f));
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
            skin.pill(g, n, playing ? t.accent2 : t.accent, playing);
            if (n.getWidth() > 28 && rowH > 11)
            {
                g.setColour(juce::Colours::white);
                g.setFont(fontOf(juce::jmin(13.0f, rowH - 2.0f)));
                g.drawText(proc.takeIsKick ? juce::String() : fullName(v.target), n, juce::Justification::centred);
            }
        }
        g.setColour(t.text.withAlpha(0.55f));
        g.setFont(fontOf(12.0f));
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
        listen.setButtonText(utf(proc.isPreviewing() ? "\xe2\x96\xa0  ARR\xc3\x8aTER" : "\xe2\x96\xb6  \xc3\x89""COUTER"));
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
        listen.setButtonText(utf(proc.isPreviewing() ? "\xe2\x96\xa0  ARR\xc3\x8aTER" : "\xe2\x96\xb6  \xc3\x89""COUTER"));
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
    ConnectPanel panel { proc, skin };
    juce::ComboBox key, scale, rhythm, kickGrid, themes;
    juce::TextButton correction[3], listen, connect, modes2[2], undo, redo, quantize, calibrate;
    juce::Slider strength, tempo, latency;
    juce::ToggleButton follow, metronome;
    juce::Rectangle<int> screen, roll, noteCard, quantCard, tempoCard;
    std::vector<View_> shown;
    std::vector<float> trail, levels;
    std::vector<juce::Rectangle<float>> boxes;
    std::vector<int> sources;
    std::vector<h2m::Note> before;
    h2m::Note original { 0, 0, 0, 0 };
    Particle particles[34] {};
    int grabbed = -1, grabbedPitch = 60, seen = 0;
    bool resizing = false, changed = false;
    float rowHeight = 20.0f, frozenRowH = 20.0f, frozenMiddle = 60.0f, beatWidth = 40.0f, frozenBeatW = 40.0f, time = 0.0f;
};

// Fenetre redimensionnable : la vue est simplement mise a l'echelle.
class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), proc(owner), view(owner)
    {
        addAndMakeVisible(view);
        const int width = proc.uiWidth;
        setResizable(true, true);
        setResizeLimits(800, 544, 1800, 1224);
        getConstrainer()->setFixedAspectRatio(1000.0 / 680.0);
        setSize(width, width * 680 / 1000);
    }
    void resized() override
    {
        view.setTransform(juce::AffineTransform::scale((float) getWidth() / 1000.0f));
        proc.uiWidth = getWidth();
    }

private:
    Processor& proc;
    View view;
};
