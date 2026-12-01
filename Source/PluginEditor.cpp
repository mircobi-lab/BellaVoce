#include "PluginEditor.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;
using namespace bellavoce;

namespace
{
constexpr int W = 1120, H = 800, playerH = 74;
const juce::Colour laneColour[numBlocks] = { C::ledBlue, C::ledGreen, C::ledGreen, C::ledRed, C::ledAmber, C::ledBlue };

juce::String noteName (float hz)
{
    if (hz <= 0) return "--";
    static const char* n[] = { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
    const int midi = juce::roundToInt (69 + 12 * std::log2 (hz / 440.f));
    return juce::String (n[(midi % 12 + 12) % 12]) + juce::String (midi / 12 - 1);
}
int centsOff (float hz)
{
    const float m = 69 + 12 * std::log2 (hz / 440.f);
    return juce::roundToInt ((m - std::round (m)) * 100.f);
}
}

BellaVoceEditor::BellaVoceEditor (BellaVoceProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.params;

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0 && id - 1 != proc.getCurrentProgram()) { proc.setCurrentProgram (id - 1); repaint(); } };
    for (auto* b : { &prevButton, &nextButton, &loadButton, &saveButton, &aButton, &bButton }) addAndMakeVisible (*b);
    prevButton.onClick = [this] { proc.setCurrentProgram (juce::jmax (0, proc.getCurrentProgram() - 1)); refreshPresets(); };
    nextButton.onClick = [this] { proc.setCurrentProgram (juce::jmin (proc.getNumPrograms() - 1, proc.getCurrentProgram() + 1)); refreshPresets(); };
    for (auto* b : { &aButton, &bButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (77);
        b->getProperties().set ("ledColour", "ffffb020");
    }
    aButton.setToggleState (true, juce::dontSendNotification);
    aButton.onClick = [this] { if (proc.activeSlot != 0) proc.recallSlot (0); };
    bButton.onClick = [this] { if (proc.activeSlot != 1) proc.recallSlot (1); };
    saveButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Salva preset BellaVoce", presetFolder().getChildFile (proc.currentName.toLowerCase() + ".bvoce"), "*.bvoce");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            proc.savePreset (f.withFileExtension ("bvoce"));
            repaint();
        });
    };
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carica preset BellaVoce", presetFolder(), "*.bvoce");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult().existsAsFile()) proc.loadPreset (fc.getResult());
            repaint();
        });
    };

    for (int b = 0; b < numBlocks; ++b)
    {
        auto& m = modules[(size_t) b];
        const juce::String id = blockIds[b];
        m.on.setClickingTogglesState (true);
        m.on.getProperties().set ("ledColour", "ff3ee05c");
        addAndMakeVisible (m.on);
        m.onA = std::make_unique<APVTS::ButtonAttachment> (s, id + "_on", m.on);
        for (auto* n : styleNames (b)) m.style.addItem (juce::String::fromUTF8 (n), m.style.getNumItems() + 1);
        addAndMakeVisible (m.style);
        m.styleA = std::make_unique<APVTS::ComboBoxAttachment> (s, id + "_sty", m.style);
        setupKnob (m.amount, id + "_amt", "QUANTITA'");
        if (b == Resonance || b == Spectral)
        {
            const juce::String mid = b == Resonance ? "resmod" : "specmod";
            m.extraButton = std::make_unique<juce::TextButton> ("MOD");
            m.extraButton->setClickingTogglesState (true);
            m.extraButton->getProperties().set ("ledColour", "ff3d8bff");
            addAndMakeVisible (*m.extraButton);
            m.extraA = std::make_unique<APVTS::ButtonAttachment> (s, mid, *m.extraButton);
            m.modKnob = std::make_unique<Knob>();
            setupKnob (*m.modKnob, mid + "amt", "MOD");
        }
        if (b == Vibrato)
        {
            m.extraButton = std::make_unique<juce::TextButton> ("SYNC");
            m.extraButton->setClickingTogglesState (true);
            m.extraButton->getProperties().set ("ledColour", "ffffb020");
            addAndMakeVisible (*m.extraButton);
            m.extraA = std::make_unique<APVTS::ButtonAttachment> (s, "vibsync", *m.extraButton);
            m.div = std::make_unique<juce::ComboBox>();
            for (auto* n : divisionNames()) m.div->addItem (n, m.div->getNumItems() + 1);
            addAndMakeVisible (*m.div);
            m.divA = std::make_unique<APVTS::ComboBoxAttachment> (s, "vibdiv", *m.div);
        }
    }

    lfoShape.addItemList ({ "SINE", "TRI", "S&H" }, 1);
    for (auto* n : divisionNames()) lfoDiv.addItem (n, lfoDiv.getNumItems() + 1);
    for (auto* c : { &lfoShape, &lfoDiv }) addAndMakeVisible (*c);
    lfoShapeA = std::make_unique<APVTS::ComboBoxAttachment> (s, "lfoshape", lfoShape);
    lfoDivA = std::make_unique<APVTS::ComboBoxAttachment> (s, "lfodiv", lfoDiv);
    lfoSync.setClickingTogglesState (true);
    lfoSync.getProperties().set ("ledColour", "ffffb020");
    addAndMakeVisible (lfoSync);
    lfoSyncA = std::make_unique<APVTS::ButtonAttachment> (s, "lfosync", lfoSync);
    setupKnob (lfoRate, "lfohz", "VELOCITA'");
    setupKnob (inKnob, "in", "INGRESSO");
    setupKnob (pitchKnob, "pitch", "INTONAZIONE");
    setupKnob (mixKnob, "mix", "MIX");
    setupKnob (outKnob, "out", "USCITA");
    for (auto* k : { &inKnob, &pitchKnob, &outKnob }) k->s.getProperties().set ("bipolar", true);
    for (auto& m : modules) if (m.modKnob) m.modKnob->s.getProperties().set ("bipolar", false);

    if (proc.isStandalone())
    {
        for (auto* b : { &openButton, &playButton, &stopButton, &loopButton, &exportButton }) addAndMakeVisible (*b);
        playButton.setClickingTogglesState (true);
        playButton.getProperties().set ("ledColour", "ff3ee05c");
        loopButton.setClickingTogglesState (true);
        loopButton.getProperties().set ("ledColour", "ffffb020");
        loopButton.setToggleState (proc.looping.load(), juce::dontSendNotification);
        openButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Apri un file audio", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) openAudio (fc.getResult()); });
        };
        playButton.onClick = [this] { proc.setPlaying (playButton.getToggleState()); };
        stopButton.onClick = [this] { proc.stopPlayer(); playButton.setToggleState (false, juce::dontSendNotification); };
        loopButton.onClick = [this] { proc.looping = loopButton.getToggleState(); };
        exportButton.onClick = [this]
        {
            if (proc.playerBuffer() == nullptr || busy.load() >= 0) return;
            auto def = proc.playerFile.getSiblingFile (proc.playerFile.getFileNameWithoutExtension() + " - BellaVoce.wav");
            chooser = std::make_unique<juce::FileChooser> ("Esporta il file elaborato", def, "*.wav");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                f = f.withFileExtension ("wav");
                busy = 0.f; playerMessage = "ESPORTAZIONE...";
                juce::Component::SafePointer<BellaVoceEditor> safe (this);
                auto* pr = &proc;
                auto* prog = &busy;
                juce::Thread::launch ([safe, pr, prog, f]
                {
                    const bool ok = pr->exportProcessed (f, [prog] (float v) { prog->store (v); });
                    juce::MessageManager::callAsync ([safe, ok, f]
                    {
                        if (safe == nullptr) return;
                        safe->busy = -1.f;
                        safe->playerMessage = ok ? "SALVATO: " + f.getFileName().toUpperCase() : juce::String ("ESPORTAZIONE NON RIUSCITA");
                        safe->repaint();
                    });
                });
            });
        };
        buildOverview();
    }

    addAndMakeVisible (lufsReset);
    lufsReset.onClick = [this] { proc.loudness.resetRequested = true; lufsI = -100; };

    refreshPresets();
    setSize (W, H + (proc.isStandalone() ? playerH : 0));
    startTimerHz (30);
}

BellaVoceEditor::~BellaVoceEditor() { setLookAndFeel (nullptr); }

void BellaVoceEditor::setupKnob (Knob& k, const juce::String& id, const juce::String& label)
{
    k.label = juce::String::fromUTF8 (label.toRawUTF8());
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    addAndMakeVisible (k.s);
    k.a = std::make_unique<APVTS::SliderAttachment> (proc.params, id, k.s);
}

void BellaVoceEditor::refreshPresets()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("MBSTUDIO91");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + juce::String::fromUTF8 (proc.getProgramName (i).toRawUTF8()), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void BellaVoceEditor::timerCallback()
{
    shown = proc.meters();
    // picchi: salita immediata, discesa di circa 20 dB al secondo, tenuta del massimo per un secondo
    auto ball = [] (float& db, float& hold, int& holdT, float peak)
    {
        const float d = juce::Decibels::gainToDecibels (peak, -100.f);
        db = d > db ? d : std::max (d, db - 0.7f);
        if (d >= hold) { hold = d; holdT = 30; } else if (--holdT <= 0) hold = std::max (-100.f, hold - 1.5f);
    };
    ball (inDb, inHold, inHoldT, proc.inPeak.exchange (0.f));
    ball (outDb, outHold, outHoldT, proc.outPeak.exchange (0.f));
    static int tick = 0;
    if (++tick % 10 == 0) lufsI = proc.loudness.integrated();
    for (int b = 0; b < numBlocks; ++b)
    {
        const float t = proc.params.getRawParameterValue (juce::String (blockIds[b]) + "_on")->load() > 0.5f ? shown.activity[(size_t) b] : 0.f;
        lane[(size_t) b] += (t - lane[(size_t) b]) * (t > lane[(size_t) b] ? 0.6f : 0.15f);
    }
    if (shown.pitchHz > 0) noteHold = 1.f; else noteHold *= 0.9f;
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresets();
    if (proc.isStandalone())
    {
        if (proc.needsReload.exchange (false) && proc.playerFile.existsAsFile()) openAudio (proc.playerFile);
        if (playButton.getToggleState() != proc.playing.load()) playButton.setToggleState (proc.playing.load(), juce::dontSendNotification);
        repaint (playerArea);
    }
    aButton.setToggleState (proc.activeSlot == 0, juce::dontSendNotification);
    bButton.setToggleState (proc.activeSlot == 1, juce::dontSendNotification);
    repaint (monitorArea);
    repaint (meterArea);
}

bool BellaVoceEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (! proc.isStandalone()) return false;
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;mp3;flac;aif;aiff;ogg")) return true;
    return false;
}

void BellaVoceEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;mp3;flac;aif;aiff;ogg")) { openAudio (juce::File (f)); return; }
}

void BellaVoceEditor::openAudio (const juce::File& f)
{
    if (busy.load() >= 0) return;
    busy = 0.5f;
    playerMessage = "CARICO " + f.getFileName().toUpperCase() + "...";
    playButton.setToggleState (false, juce::dontSendNotification);
    repaint();
    juce::Component::SafePointer<BellaVoceEditor> safe (this);
    auto* pr = &proc;
    juce::Thread::launch ([safe, pr, f]
    {
        const auto err = pr->loadAudioFile (f);
        juce::MessageManager::callAsync ([safe, err]
        {
            if (safe == nullptr) return;
            safe->busy = -1.f;
            safe->playerMessage = err;
            safe->buildOverview();
            safe->repaint();
        });
    });
}

void BellaVoceEditor::buildOverview()
{
    overview.clear();
    auto b = proc.playerBuffer();
    if (b == nullptr || b->getNumSamples() == 0) return;
    const int bins = 900, n = b->getNumSamples();
    overview.assign ((size_t) bins, 0.f);
    for (int i = 0; i < bins; ++i)
    {
        const int s0 = (int) ((juce::int64) n * i / bins), s1 = (int) ((juce::int64) n * (i + 1) / bins);
        float pk = 0;
        for (int c = 0; c < b->getNumChannels(); ++c) pk = juce::jmax (pk, b->getMagnitude (c, s0, juce::jmax (1, s1 - s0)));
        overview[(size_t) i] = pk;
    }
}

void BellaVoceEditor::mouseDown (const juce::MouseEvent& e)
{
    if (proc.isStandalone() && waveArea.contains (e.getPosition()) && proc.playLength() > 0)
        proc.seek ((e.position.x - (float) waveArea.getX()) / (float) waveArea.getWidth());
}
void BellaVoceEditor::mouseDrag (const juce::MouseEvent& e) { mouseDown (e); }

void BellaVoceEditor::paintPlayer (juce::Graphics& g)
{
    auto f = playerArea.toFloat();
    ui::paintEngravedLine (g, f.getTopLeft(), f.getTopRight());
    ui::paintChip (g, juce::Rectangle<float> (f.getX(), f.getY() + 5.f, 70.f, 15.f), "LETTORE");
    auto wa = waveArea.toFloat();
    ui::paintRecess (g, wa);
    auto in = wa.reduced (6.f, 4.f);
    const juce::int64 len = proc.playLength();
    const float frac = len > 0 ? (float) proc.playPos.load() / (float) len : 0.f;
    if (! overview.empty())
    {
        const float cy = in.getCentreY(), h = in.getHeight() * 0.48f;
        for (size_t i = 0; i < overview.size(); ++i)
        {
            const float x = in.getX() + in.getWidth() * (float) i / (float) overview.size();
            const bool done = (float) i / (float) overview.size() < frac;
            g.setColour ((done ? C::ledGreen : C::printDim).withAlpha (done ? 0.9f : 0.45f));
            const float a = juce::jmin (1.f, overview[i]) * h;
            g.drawVerticalLine ((int) x, cy - a, cy + a + 1.f);
        }
        g.setColour (C::print);
        g.drawVerticalLine ((int) (in.getX() + in.getWidth() * frac), in.getY(), in.getBottom());
    }
    juce::String text;
    if (busy.load() >= 0) text = playerMessage + (playerMessage.startsWith ("ESPORT") ? "  " + juce::String (juce::roundToInt (busy.load() * 100.f)) + "%" : juce::String());
    else if (playerMessage.isNotEmpty()) text = playerMessage;
    else if (len > 0)
    {
        auto t = [] (double sec) { const int s = (int) sec; return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
        text = proc.playerName.toUpperCase() + "   " + t ((double) proc.playPos.load() / proc.playerRate()) + " / " + t ((double) len / proc.playerRate());
    }
    else text = "APRI O TRASCINA QUI UN FILE MP3, WAV O FLAC";
    g.setFont (ui::Fonts::label (12.f));
    g.setColour (C::print);
    g.drawText (text, in.reduced (8.f, 0.f), overview.empty() ? juce::Justification::centred : juce::Justification::topLeft, true);
}

void BellaVoceEditor::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    if (proc.isStandalone())
    {
        playerArea = r.removeFromBottom (playerH - 8);
        r.removeFromBottom (8);
        auto p = playerArea.withTrimmedTop (26);
        openButton.setBounds (p.removeFromLeft (100).withSizeKeepingCentre (100, 28)); p.removeFromLeft (8);
        playButton.setBounds (p.removeFromLeft (72).withSizeKeepingCentre (72, 28)); p.removeFromLeft (6);
        stopButton.setBounds (p.removeFromLeft (64).withSizeKeepingCentre (64, 28)); p.removeFromLeft (6);
        loopButton.setBounds (p.removeFromLeft (68).withSizeKeepingCentre (68, 28)); p.removeFromLeft (12);
        exportButton.setBounds (p.removeFromRight (120).withSizeKeepingCentre (120, 28)); p.removeFromRight (12);
        waveArea = p.withSizeKeepingCentre (p.getWidth(), 40);
    }
    header = r.removeFromTop (54);
    {
        auto h = header;
        bButton.setBounds (h.removeFromRight (44).withSizeKeepingCentre (44, 28)); h.removeFromRight (4);
        aButton.setBounds (h.removeFromRight (44).withSizeKeepingCentre (44, 28)); h.removeFromRight (12);
        saveButton.setBounds (h.removeFromRight (76).withSizeKeepingCentre (76, 28)); h.removeFromRight (6);
        loadButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 28)); h.removeFromRight (12);
        nextButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        presetBox.setBounds (h.removeFromRight (250).withSizeKeepingCentre (250, 28));
        prevButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
    }
    r.removeFromTop (6);
    monitorArea = r.removeFromTop (226);
    {
        auto m = monitorArea.reduced (10, 8);
        meterArea = m.removeFromRight (250);
        waveArea2 = m.removeFromBottom (66);
        lufsReset.setBounds (meterArea.getRight() - 62, meterArea.getBottom() - 24, 60, 22);
    }
    r.removeFromTop (12);
    auto bottom = r.removeFromBottom (140);
    const int mw = (r.getWidth() - 2 * 14) / 3, mh = (r.getHeight() - 12) / 2;
    for (int b = 0; b < numBlocks; ++b)
    {
        auto& m = modules[(size_t) b];
        m.area = { r.getX() + (b % 3) * (mw + 14), r.getY() + (b / 3) * (mh + 12), mw, mh };
        auto a = m.area.withTrimmedTop (26);
        m.on.setBounds (m.area.getRight() - 56, m.area.getY() + 2, 56, 22);
        auto left = a.removeFromLeft (a.getWidth() * 55 / 100).reduced (0, 4);
        m.style.setBounds (left.removeFromTop (26));
        left.removeFromTop (8);
        if (m.extraButton) m.extraButton->setBounds (left.removeFromTop (24).removeFromLeft (72));
        if (m.div) { left.removeFromTop (6); m.div->setBounds (left.removeFromTop (24).removeFromLeft (90)); }
        if (m.modKnob) m.modKnob->s.setBounds (left.withTrimmedTop (16).removeFromLeft (80).withTrimmedBottom (0));
        m.amount.s.setBounds (a.withTrimmedTop (16).reduced (6, 0));
    }

    bottom.removeFromTop (12);
    modArea = bottom.removeFromLeft (bottom.getWidth() / 2 - 7);
    bottom.removeFromLeft (14);
    globalArea = bottom;
    {
        auto a = modArea.withTrimmedTop (28);
        auto col = a.removeFromLeft (120);
        lfoShape.setBounds (col.removeFromTop (26).withTrimmedTop (0));
        col.removeFromTop (10);
        lfoSync.setBounds (col.removeFromTop (24).removeFromLeft (80));
        col.removeFromTop (8);
        lfoDiv.setBounds (col.removeFromTop (24).removeFromLeft (90));
        a.removeFromLeft (10);
        lfoRate.s.setBounds (a.removeFromLeft (110).withTrimmedTop (16));
    }
    {
        auto a = globalArea.withTrimmedTop (28);
        const int kw = a.getWidth() / 4;
        for (auto* k : { &inKnob, &pitchKnob, &mixKnob, &outKnob }) k->s.setBounds (a.removeFromLeft (kw).withTrimmedTop (16).reduced (4, 0));
    }
}

void BellaVoceEditor::paintKnobLabel (juce::Graphics& g, const Knob& k)
{
    auto b = k.s.getBounds().toFloat();
    ui::paintPrinted (g, b.withY (b.getY() - 15.f).withHeight (13.f), k.label, 11.f);
}

void BellaVoceEditor::paintMonitor (juce::Graphics& g, juce::Rectangle<float> a)
{
    ui::paintRecess (g, a);
    paintWaves (g, waveArea2.toFloat());
    paintLufs (g, meterArea.toFloat());
    auto in = a.reduced (14.f, 10.f).withTrimmedRight ((float) meterArea.getWidth() + 10.f).withTrimmedBottom ((float) waveArea2.getHeight() + 6.f);
    // nota cantata
    auto noteA = in.removeFromLeft (220.f);
    const bool hasPitch = shown.pitchHz > 0;
    g.setColour ((hasPitch ? C::print : C::printDim).withAlpha (hasPitch ? 1.f : 0.35f + 0.3f * noteHold));
    g.setFont (ui::Fonts::display (64.f));
    g.drawText (noteName (shown.pitchHz), noteA.removeFromTop (84.f), juce::Justification::centredLeft, false);
    g.setFont (ui::Fonts::label (14.f));
    g.setColour (C::printDim);
    const juce::String info = hasPitch ? juce::String (shown.pitchHz, 1) + " Hz   " + (centsOff (shown.pitchHz) >= 0 ? "+" : "") + juce::String (centsOff (shown.pitchHz)) + " CENT"
                                       : juce::String ("NESSUNA NOTA");
    g.drawText (info, noteA.removeFromTop (18.f), juce::Justification::centredLeft, false);
    g.drawText ("USCITA " + juce::String (shown.outPitchSemis >= 0 ? "+" : "") + juce::String (shown.outPitchSemis, 2) + " ST   FORMANTI "
                + juce::String (shown.formantSemis >= 0 ? "+" : "") + juce::String (shown.formantSemis, 1),
                noteA.removeFromTop (18.f), juce::Justification::centredLeft, false);

    // corsie di attivita' dei sei blocchi
    in.removeFromLeft (10.f); in.removeFromRight (16.f);
    const float lh = in.getHeight() / numBlocks;
    for (int b = 0; b < numBlocks; ++b)
    {
        auto row = juce::Rectangle<float> (in.getX(), in.getY() + b * lh, in.getWidth(), lh).reduced (0.f, 3.f);
        const bool on = proc.params.getRawParameterValue (juce::String (blockIds[b]) + "_on")->load() > 0.5f;
        ui::paintLed (g, { row.getX() + 6.f, row.getCentreY() }, 4.f, laneColour[b], on ? 0.35f + 0.65f * lane[(size_t) b] : 0.f);
        g.setFont (ui::Fonts::label (12.f));
        g.setColour (on ? C::print : C::printDim.withAlpha (0.5f));
        g.drawText (blockName (b), row.withX (row.getX() + 18.f).withWidth (110.f), juce::Justification::centredLeft, false);
        auto bar = row.withTrimmedLeft (132.f).reduced (0.f, 4.f);
        g.setColour (juce::Colour (0xff111214)); g.fillRect (bar);
        if (on)
        {
            g.setColour (laneColour[b].withAlpha (0.85f));
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.f, 1.f, lane[(size_t) b])));
            const int sty = juce::roundToInt (proc.params.getRawParameterValue (juce::String (blockIds[b]) + "_sty")->load());
            g.setColour (C::print.withAlpha (0.8f));
            g.setFont (ui::Fonts::label (10.f));
            g.drawText (juce::String::fromUTF8 (styleNames (b)[(size_t) juce::jlimit (0, (int) styleNames (b).size() - 1, sty)]),
                        bar.reduced (6.f, 0.f), juce::Justification::centredRight, false);
        }
    }
}

void BellaVoceEditor::paintLedMeter (juce::Graphics& g, juce::Rectangle<float> r, float db, float holdDb, const juce::String& label)
{
    // misuratore a LED da -60 a +3 dB: verde fino a -6, ambra fino a 0, rosso oltre
    ui::paintPrinted (g, r.removeFromBottom (13.f), label, 10.f);
    const int segs = 32;
    const float lo = -60.f, hi = 3.f, gap = 2.f;
    const float h = (r.getHeight() - gap * (segs - 1)) / segs;
    auto colourFor = [] (float d) { return d >= 0.f ? C::ledRed : (d >= -6.f ? C::ledAmber : C::ledGreen); };
    const int holdSeg = (int) std::floor ((holdDb - lo) / (hi - lo) * segs);
    for (int i = 0; i < segs; ++i)
    {
        const float segDb = lo + (hi - lo) * (i + 0.5f) / segs;
        auto seg = juce::Rectangle<float> (r.getX(), r.getBottom() - (i + 1) * h - i * gap, r.getWidth(), h);
        const bool lit = db >= segDb || i == holdSeg;
        g.setColour (lit ? colourFor (segDb) : colourFor (segDb).withAlpha (0.12f));
        g.fillRoundedRectangle (seg, 1.f);
        if (lit) { g.setColour (colourFor (segDb).withAlpha (0.25f)); g.fillRoundedRectangle (seg.expanded (1.5f), 2.f); }
    }
}

void BellaVoceEditor::paintLufs (juce::Graphics& g, juce::Rectangle<float> a)
{
    auto meters = a.removeFromLeft (96.f).reduced (4.f, 4.f);
    // scala in dB accanto ai LED
    paintLedMeter (g, meters.removeFromLeft (28.f), inDb, inHold, "IN");
    auto scale = meters.removeFromLeft (30.f).withTrimmedBottom (13.f);
    g.setFont (ui::Fonts::label (9.f));
    for (float d : { 0.f, -6.f, -12.f, -24.f, -48.f })
    {
        const float y = scale.getBottom() - (d + 60.f) / 63.f * scale.getHeight();
        g.setColour (d >= 0 ? C::ledRed : (d >= -6 ? C::ledAmber : C::printDim));
        g.drawText (juce::String ((int) d), juce::Rectangle<float> (scale.getX(), y - 5.f, scale.getWidth(), 10.f), juce::Justification::centred, false);
    }
    paintLedMeter (g, meters.removeFromLeft (28.f), outDb, outHold, "OUT");

    // loudness
    a.removeFromLeft (8.f);
    const float m = proc.loudness.momentary.load(), s = proc.loudness.shortTerm.load();
    auto txt = [] (float v) { return v <= -99.f ? juce::String ("--") : juce::String (v, 1); };
    auto zone = [] (float v) { return v > -9.f ? C::ledRed : (v > -14.f ? C::ledAmber : C::ledGreen); };   // -14 LUFS: livello delle piattaforme di ascolto
    auto row = [&] (const juce::String& lbl, float v, bool big)
    {
        auto r = a.removeFromTop (big ? 46.f : 26.f);
        g.setFont (ui::Fonts::label (11.f)); g.setColour (C::printDim);
        g.drawText (lbl, r.removeFromLeft (64.f), juce::Justification::centredLeft, false);
        g.setFont (big ? ui::Fonts::display (40.f) : ui::Fonts::display (22.f));
        g.setColour (v <= -99.f ? C::printDim : zone (v));
        g.drawText (txt (v), r, juce::Justification::centredLeft, false);
    };
    ui::paintPrinted (g, a.removeFromTop (14.f), "LOUDNESS (LUFS)", 10.f, juce::Justification::left);
    row ("MOMENT.", m, true);
    row ("BREVE", s, false);
    row ("INTEGR.", lufsI, false);
    // barra della loudness momentanea, da -40 a 0
    auto bar = a.removeFromTop (14.f).withTrimmedRight (4.f);
    const int segs = 20;
    for (int i = 0; i < segs; ++i)
    {
        const float v = -40.f + 40.f * (i + 0.5f) / segs;
        auto sg = juce::Rectangle<float> (bar.getX() + i * bar.getWidth() / segs, bar.getY(), bar.getWidth() / segs - 2.f, bar.getHeight());
        g.setColour (m >= v ? zone (v) : zone (v).withAlpha (0.12f));
        g.fillRoundedRectangle (sg, 1.f);
    }
}

void BellaVoceEditor::paintWaves (juce::Graphics& g, juce::Rectangle<float> a)
{
    g.setColour (juce::Colour (0xff0b0c0d));
    g.fillRect (a);
    auto lane = [&] (juce::Rectangle<float> r, const bellavoce::WaveHistory& w, juce::Colour c, const juce::String& lbl)
    {
        const int n = bellavoce::WaveHistory::size;
        const float cy = r.getCentreY(), h = r.getHeight() * 0.5f;
        g.setColour (C::engrave); g.drawHorizontalLine ((int) cy, r.getX(), r.getRight());
        for (int x = 0; x < (int) r.getWidth(); ++x)
        {
            const int i = x * n / (int) r.getWidth();
            const float lo = juce::jlimit (-1.f, 1.f, w.minAt (i)), hi = juce::jlimit (-1.f, 1.f, w.maxAt (i));
            const float peak = std::max (std::abs (lo), std::abs (hi));
            g.setColour (peak >= 0.999f ? C::ledRed : (peak >= 0.5f ? C::ledAmber : c));      // oltre -6 dB ambra, a 0 dB rosso
            g.drawVerticalLine ((int) r.getX() + x, cy - hi * h, cy - lo * h + 1.f);
        }
        g.setFont (ui::Fonts::label (10.f)); g.setColour (C::printDim);
        g.drawText (lbl, r.reduced (4.f, 0.f), juce::Justification::topLeft, false);
    };
    auto top = a.removeFromTop (a.getHeight() / 2.f);
    lane (top.reduced (0.f, 1.f), proc.inWave, C::printDim, "IN");
    lane (a.reduced (0.f, 1.f), proc.outWave, C::ledGreen, "OUT");
}

void BellaVoceEditor::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    ui::paintBrand (g, header.toFloat().removeFromLeft (340).withSizeKeepingCentre (340, 36), "BELLAVOCE");
    ui::paintPrinted (g, juce::Rectangle<float> ((float) presetBox.getX(), (float) presetBox.getBottom() + 1.f, (float) presetBox.getWidth(), 12.f),
                      proc.currentName, 10.f);

    auto section = [&] (juce::Rectangle<int> a, const juce::String& title)
    {
        auto f = a.toFloat();
        ui::paintEngravedLine (g, f.getTopLeft(), f.getTopRight());
        ui::paintChip (g, juce::Rectangle<float> (f.getX(), f.getY() + 5.f, 12.f + (float) title.length() * 7.4f, 15.f), title);
    };
    paintMonitor (g, monitorArea.toFloat());
    for (int b = 0; b < numBlocks; ++b)
    {
        auto& m = modules[(size_t) b];
        section (m.area, blockName (b));
        paintKnobLabel (g, m.amount);
        if (m.modKnob) paintKnobLabel (g, *m.modKnob);
    }
    section (modArea, "MODULAZIONE");
    ui::paintPrinted (g, juce::Rectangle<float> ((float) modArea.getRight() - 220.f, (float) modArea.getY() + 6.f, 220.f, 13.f), "AGISCE SU RISONANZA E SPETTRO", 10.f, juce::Justification::right);
    paintKnobLabel (g, lfoRate);
    section (globalArea, "GLOBALE");
    for (auto* k : { &inKnob, &pitchKnob, &mixKnob, &outKnob }) paintKnobLabel (g, *k);
    ui::paintPrinted (g, juce::Rectangle<float> ((float) globalArea.getRight() - 260.f, (float) globalArea.getY() + 6.f, 260.f, 13.f),
                      "LATENZA " + juce::String (juce::roundToInt (proc.getLatencySamples() * 1000.0 / juce::jmax (1.0, proc.getSampleRate()))) + " MS", 10.f, juce::Justification::right);
    if (proc.isStandalone()) paintPlayer (g);
    else ui::paintLogo (g, getLocalBounds().toFloat().removeFromBottom (12.f).removeFromRight (120.f), false, ui::Imprint::debossed, juce::Justification::right);
}
