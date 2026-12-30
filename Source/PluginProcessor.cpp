#include "PluginProcessor.h"

class TascamLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, const float rotaryStartAngle,
                          const float rotaryEndAngle, juce::Slider& slider) override
    {
        auto radius = (float)juce::jmin(width / 2, height / 2) - 3.0f;
        auto centreX = (float)x + (float)width * 0.5f;
        auto centreY = (float)y + (float)height * 0.5f;
        auto rx = centreX - radius;
        auto ry = centreY - radius;
        auto rw = radius * 2.0f;
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        bool isRedGain = slider.getProperties().contains("isRedGain");
        bool isBigPitch = slider.getProperties().contains("isBigPitch");

        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.fillEllipse(rx + 1.5f, ry + 2.0f, rw, rw);

        if (isRedGain)
            g.setColour(juce::Colour(0xffb83227));
        else if (isBigPitch)
            g.setColour(juce::Colour(0xff4a453e));
        else
            g.setColour(juce::Colour(0xff5c5346));

        g.fillEllipse(rx, ry, rw, rw);

        g.setColour(juce::Colour(0xff2b2620));
        g.drawEllipse(rx, ry, rw, rw, 1.5f);

        float innerR = radius * 0.72f;
        g.setColour(isRedGain ? juce::Colour(0xffd64538) : juce::Colour(0xff736857));
        g.fillEllipse(centreX - innerR, centreY - innerR, innerR * 2.0f, innerR * 2.0f);

        juce::Path p;
        auto pointerLength = radius * 0.85f;
        auto pointerThickness = isBigPitch ? 3.0f : 2.0f;
        p.addRectangle(-pointerThickness * 0.5f, -radius, pointerThickness, pointerLength);
        p.applyTransform(juce::AffineTransform::rotation(angle).translated(centreX, centreY));

        g.setColour(juce::Colours::white);
        g.fillPath(p);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        float trackX = x + width * 0.5f;
        g.setColour(juce::Colour(0xff1e1b18));
        g.fillRoundedRectangle(trackX - 3.0f, (float)y, 6.0f, (float)height, 2.0f);

        g.setColour(juce::Colour(0xff4a443c));
        for (int i = 0; i <= 10; ++i)
        {
            float tickY = y + (height / 10.0f) * i;
            g.drawLine(trackX - 12.0f, tickY, trackX - 5.0f, tickY, 1.0f);
            g.drawLine(trackX + 5.0f, tickY, trackX + 12.0f, tickY, 1.0f);
        }

        float capW = 24.0f;
        float capH = 34.0f;
        float capX = trackX - capW * 0.5f;
        float capY = juce::jlimit((float)y, (float)(y + height - capH), sliderPos - capH * 0.5f);

        g.setColour(juce::Colours::black.withAlpha(0.4f));
        g.fillRoundedRectangle(capX + 2.0f, capY + 2.0f, capW, capH, 3.0f);

        g.setColour(juce::Colour(0xff473f35));
        g.fillRoundedRectangle(capX, capY, capW, capH, 3.0f);

        g.setColour(juce::Colour(0xff26221c));
        g.drawRoundedRectangle(capX, capY, capW, capH, 3.0f, 1.2f);

        g.setColour(juce::Colours::white);
        g.fillRect(capX + 2.0f, capY + capH * 0.5f - 1.0f, capW - 4.0f, 2.0f);
    }
};

class Portastudio424Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    Portastudio424Editor(Portastudio424Processor& p)
        : AudioProcessorEditor(&p), processor(p)
    {
        setLookAndFeel(&tascamLook);
        setSize(860, 560);

        for (int ch = 0; ch < 4; ++ch)
        {
            juce::String prefix = "ch" + juce::String(ch + 1) + "_";

            setupKnob(gainKnobs[ch], true, false);
            gainAtt[ch] = std::make_unique<SliderAtt>(processor.apvts, prefix + "gain", gainKnobs[ch]);

            setupKnob(lowKnobs[ch], false, false);
            lowAtt[ch] = std::make_unique<SliderAtt>(processor.apvts, prefix + "low", lowKnobs[ch]);

            setupKnob(lowMidKnobs[ch], false, false);
            lowMidAtt[ch] = std::make_unique<SliderAtt>(processor.apvts, prefix + "lowmid", lowMidKnobs[ch]);

            setupKnob(highMidKnobs[ch], false, false);
            highMidAtt[ch] = std::make_unique<SliderAtt>(processor.apvts, prefix + "highmid", highMidKnobs[ch]);

            setupKnob(highKnobs[ch], false, false);
            highAtt[ch] = std::make_unique<SliderAtt>(processor.apvts, prefix + "high", highKnobs[ch]);

            faders[ch].setSliderStyle(juce::Slider::LinearVertical);
            faders[ch].setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            faders[ch].setDoubleClickReturnValue(true, 0.0);
            addAndMakeVisible(faders[ch]);
            faderAtt[ch] = std::make_unique<SliderAtt>(processor.apvts, prefix + "fader", faders[ch]);

            addAndMakeVisible(routeButtons[ch]);
            updateRouteButtonText(ch);
            routeButtons[ch].onClick = [this, ch] { showRoutingMenu(ch); };
            routeButtons[ch].addMouseListener(this, false);
        }

        masterFader.setSliderStyle(juce::Slider::LinearVertical);
        masterFader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        masterFader.setDoubleClickReturnValue(true, 0.0);
        addAndMakeVisible(masterFader);
        masterFaderAtt = std::make_unique<SliderAtt>(processor.apvts, "master_fader", masterFader);

        glueButton.setButtonText("GLUE");
        glueButton.setClickingTogglesState(true);
        glueButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff524a40));
        glueButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffd97724));
        addAndMakeVisible(glueButton);
        glueAtt = std::make_unique<ButtonAtt>(processor.apvts, "master_glue", glueButton);

        dbxButton.setClickingTogglesState(true);
        dbxButton.onClick = [this] { updateDbxButton(); };
        addAndMakeVisible(dbxButton);
        dbxAtt = std::make_unique<ButtonAtt>(processor.apvts, "tape_dbx", dbxButton);
        updateDbxButton();

        setupKnob(pitchKnob, false, true);
        pitchKnob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
        pitchKnob.setTextValueSuffix(" st");
        pitchKnob.setColour(juce::Slider::textBoxTextColourId, juce::Colours::black);
        pitchKnob.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        pitchAtt = std::make_unique<SliderAtt>(processor.apvts, "tape_pitch", pitchKnob);

        pitchResetBtn.setButtonText("0 st");
        pitchResetBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a453e));
        pitchResetBtn.onClick = [this] {
            if (auto* param = processor.apvts.getParameter("tape_pitch"))
                param->setValueNotifyingHost(param->convertTo0to1(0.0f));
        };
        addAndMakeVisible(pitchResetBtn);

        for (int t = 0; t < 3; ++t)
        {
            juce::String names[3] = { "TYPE I (Normal)", "TYPE II (CrO2)", "TYPE IV (Metal)" };
            tapeTypeButtons[t].setButtonText(names[t]);
            tapeTypeButtons[t].setClickingTogglesState(false);
            tapeTypeButtons[t].onClick = [this, t] {
                if (auto* param = processor.apvts.getParameter("tape_type"))
                    param->setValueNotifyingHost(param->convertTo0to1((float)t));
                updateTapeTypeButtons();
            };
            addAndMakeVisible(tapeTypeButtons[t]);
        }
        updateTapeTypeButtons();

        startTimerHz(30);
    }

    ~Portastudio424Editor() override
    {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        for (int ch = 0; ch < 4; ++ch)
        {
            if (e.eventComponent == &routeButtons[ch] && e.mods.isRightButtonDown())
            {
                showRoutingMenu(ch);
                return;
            }
        }

        if (meterBounds.contains(e.getPosition()))
        {
            processor.masterClipped.store(false);
            repaint(meterBounds);
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xffc9c0b1));

        g.setColour(juce::Colour(0xff3b352e));
        g.drawRect(getLocalBounds(), 4);

        for (int ch = 0; ch < 5; ++ch)
        {
            int x = 18 + ch * 96;
            g.setColour(juce::Colour(0xffb5ab9b));
            g.fillRoundedRectangle((float)x, 16.0f, 88.0f, 526.0f, 6.0f);
            g.setColour(juce::Colour(0xff8c8273));
            g.drawRoundedRectangle((float)x, 16.0f, 88.0f, 526.0f, 6.0f, 1.2f);

            g.setColour(juce::Colour(0xff2b2620));
            g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
            juce::String title = (ch < 4) ? ("CH " + juce::String(ch + 1)) : "MASTER";
            g.drawText(title, x, 20, 88, 20, juce::Justification::centred);
        }

        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.setColour(juce::Colour(0xff332d26));
        for (int ch = 0; ch < 4; ++ch)
        {
            int x = 18 + ch * 96;
            g.drawText("GAIN",   x, 86,  88, 12, juce::Justification::centred);
            g.drawText("HIGH",   x, 144, 88, 12, juce::Justification::centred);
            g.drawText("HI-MID", x, 202, 88, 12, juce::Justification::centred);
            g.drawText("LO-MID", x, 260, 88, 12, juce::Justification::centred);
            g.drawText("LOW",    x, 318, 88, 12, juce::Justification::centred);
        }

        juce::Rectangle<int> deckArea(510, 16, 332, 526);
        g.setColour(juce::Colour(0xffb5ab9b));
        g.fillRoundedRectangle(deckArea.toFloat(), 6.0f);
        g.setColour(juce::Colour(0xff8c8273));
        g.drawRoundedRectangle(deckArea.toFloat(), 6.0f, 1.2f);

        g.setColour(juce::Colour(0xffc9402e));
        g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
        g.drawText("TASCAM", 525, 26, 130, 24, juce::Justification::left);

        g.setColour(juce::Colour(0xff2b2620));
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.drawText("PORTASTUDIO 424", 650, 28, 180, 22, juce::Justification::right);

        juce::Rectangle<float> cassetteBox(526.0f, 60.0f, 300.0f, 175.0f);
        g.setColour(juce::Colour(0xff292622));
        g.fillRoundedRectangle(cassetteBox, 8.0f);
        g.setColour(juce::Colour(0xff4f4940));
        g.drawRoundedRectangle(cassetteBox, 8.0f, 2.0f);

        g.setColour(juce::Colour(0xff3d3832));
        g.fillRoundedRectangle(546.0f, 78.0f, 260.0f, 115.0f, 4.0f);

        drawTapeReel(g, 610.0f, 135.0f, reelAngle);
        drawTapeReel(g, 742.0f, 135.0f, reelAngle);

        g.setColour(juce::Colour(0xff1c1a17));
        g.fillRect(646.0f, 120.0f, 60.0f, 30.0f);

        int tapeType = (int)processor.apvts.getRawParameterValue("tape_type")->load();
        juce::String tapeLabel = (tapeType == 0) ? "TYPE I - NORMAL POSITION"
                               : (tapeType == 1) ? "TYPE II - HIGH BIAS CrO2"
                                                 : "TYPE IV - METAL POSITION";
        g.setColour(juce::Colour(0xffe0d6c3));
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(tapeLabel, 546, 172, 260, 16, juce::Justification::centred);

        g.setColour(juce::Colour(0xff2b2620));
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText("PITCH CONTROL (-12 / +12)", 526, 250, 300, 18, juce::Justification::centred);

        g.drawText("TAPE FORMULA & dbx NOISE REDUCTION", 526, 392, 300, 18, juce::Justification::centred);

        drawMasterMeter(g);
    }

    void resized() override
    {
        for (int ch = 0; ch < 4; ++ch)
        {
            int x = 18 + ch * 96;
            int knobSize = 42;
            int knobX = x + (88 - knobSize) / 2;

            gainKnobs[ch].setBounds(knobX, 42, knobSize, knobSize);
            highKnobs[ch].setBounds(knobX, 100, knobSize, knobSize);
            highMidKnobs[ch].setBounds(knobX, 158, knobSize, knobSize);
            lowMidKnobs[ch].setBounds(knobX, 216, knobSize, knobSize);
            lowKnobs[ch].setBounds(knobX, 274, knobSize, knobSize);

            faders[ch].setBounds(x + 22, 336, 44, 168);
            routeButtons[ch].setBounds(x + 6, 510, 76, 24);
        }

        int mx = 402;
        glueButton.setBounds(mx + 12, 48, 64, 32);
        meterBounds = juce::Rectangle<int>(mx + 24, 92, 40, 228);
        masterFader.setBounds(mx + 22, 336, 44, 195);

        pitchKnob.setBounds(626, 272, 100, 105);
        pitchResetBtn.setBounds(745, 308, 55, 26);

        for (int t = 0; t < 3; ++t)
        {
            tapeTypeButtons[t].setBounds(530 + t * 99, 416, 94, 34);
        }

        dbxButton.setBounds(530, 462, 292, 34);
    }

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override
    {
        float pitch = processor.apvts.getRawParameterValue("tape_pitch")->load();
        float speedFactor = std::pow(2.0f, pitch / 12.0f);
        reelAngle += 0.04f * speedFactor;
        if (reelAngle > juce::MathConstants<float>::twoPi)
            reelAngle -= juce::MathConstants<float>::twoPi;

        updateTapeTypeButtons();
        updateDbxButton();
        for (int ch = 0; ch < 4; ++ch)
            updateRouteButtonText(ch);

        repaint();
    }

    void setupKnob(juce::Slider& s, bool isRed, bool isBig)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        if (isRed) s.getProperties().set("isRedGain", true);
        if (isBig) s.getProperties().set("isBigPitch", true);
        addAndMakeVisible(s);
    }

    void showRoutingMenu(int ch)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader("Canal " + juce::String(ch + 1) + " - Entradas Roteadas");

        int currentSrc = (int)processor.apvts.getRawParameterValue("ch" + juce::String(ch + 1) + "_src")->load();

        // Verifica se ha alguma entrada Sidechain ativa/mapeada no FL Studio
        bool anyScActive = false;
        for (int busIdx = 1; busIdx <= 4; ++busIdx)
        {
            if (processor.busEnabledState[busIdx].load() || processor.busHasSignal[busIdx].load())
                anyScActive = true;
        }

        // Mostra sempre Main In, as entradas SC realmente roteadas no FL Studio e Mute/Off
        for (int busIdx = 0; busIdx <= 4; ++busIdx)
        {
            bool isEnabled = processor.busEnabledState[busIdx].load();
            bool hasSig    = processor.busHasSignal[busIdx].load();
            bool isCurrent = (currentSrc == busIdx);

            // Se existem canais roteados no wrapper, filtra para mostrar apenas os conectados (ou o selecionado)
            if (busIdx > 0 && anyScActive && !isEnabled && !hasSig && !isCurrent)
                continue;

            juce::String label;
            if (busIdx == 0)
            {
                label = "Insert Principal (Main In)";
            }
            else
            {
                label = "Insert Roteado " + juce::String(busIdx) + " (SC " + juce::String(busIdx) + ")";
                if (hasSig)
                    label += "  [SINAL ATIVO]";
            }

            menu.addItem(busIdx + 1, label, true, isCurrent);
        }

        if (!anyScActive)
        {
            menu.addSeparator();
            menu.addItem(99, "Dica: Engrenagem > Processing > Auto map inputs", false, false);
        }

        menu.addSeparator();
        menu.addItem(6, "Mute / Off", true, currentSrc == 5);

        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&routeButtons[ch]),
                           [this, ch](int result)
                           {
                               if (result >= 1 && result <= 6)
                               {
                                   if (auto* param = processor.apvts.getParameter("ch" + juce::String(ch + 1) + "_src"))
                                       param->setValueNotifyingHost(param->convertTo0to1((float)(result - 1)));
                                   updateRouteButtonText(ch);
                               }
                           });
    }

    void updateRouteButtonText(int ch)
    {
        int src = (int)processor.apvts.getRawParameterValue("ch" + juce::String(ch + 1) + "_src")->load();
        juce::String labels[6] = { "MAIN IN", "IN 1 (SC1)", "IN 2 (SC2)", "IN 3 (SC3)", "IN 4 (SC4)", "OFF" };
        routeButtons[ch].setButtonText(labels[juce::jlimit(0, 5, src)]);

        bool activeSignal = (src >= 0 && src <= 4) && processor.busHasSignal[src].load();
        if (src == 5)
            routeButtons[ch].setColour(juce::TextButton::buttonColourId, juce::Colour(0xff3a3530));
        else if (activeSignal)
            routeButtons[ch].setColour(juce::TextButton::buttonColourId, juce::Colour(0xff26734d));
        else
            routeButtons[ch].setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2b5944));
    }

    void updateTapeTypeButtons()
    {
        int current = (int)processor.apvts.getRawParameterValue("tape_type")->load();
        for (int t = 0; t < 3; ++t)
        {
            tapeTypeButtons[t].setColour(juce::TextButton::buttonColourId,
                                         (t == current) ? juce::Colour(0xffc9402e) : juce::Colour(0xff4a453e));
        }
    }

    void updateDbxButton()
    {
        bool dbxOn = processor.apvts.getRawParameterValue("tape_dbx")->load() > 0.5f;
        dbxButton.setButtonText(dbxOn ? "dbx NR: ON (Chiado Reduzido)" : "dbx NR: OFF (Lo-Fi Tape Hiss Ativo)");
        dbxButton.setColour(juce::TextButton::buttonColourId,
                            dbxOn ? juce::Colour(0xff2b5944) : juce::Colour(0xff9e5b25));
        dbxButton.setColour(juce::TextButton::buttonOnColourId,
                            dbxOn ? juce::Colour(0xff2b5944) : juce::Colour(0xff9e5b25));
    }

    void drawTapeReel(juce::Graphics& g, float cx, float cy, float angle)
    {
        float r = 24.0f;
        g.setColour(juce::Colour(0xffdcd3c1));
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour(juce::Colour(0xff1f1c18));
        g.fillEllipse(cx - 10.0f, cy - 10.0f, 20.0f, 20.0f);

        for (int i = 0; i < 3; ++i)
        {
            float a = angle + i * (juce::MathConstants<float>::twoPi / 3.0f);
            float x1 = cx + std::cos(a) * 10.0f;
            float y1 = cy + std::sin(a) * 10.0f;
            float x2 = cx + std::cos(a) * 21.0f;
            float y2 = cy + std::sin(a) * 21.0f;
            g.setColour(juce::Colour(0xff2b2620));
            g.drawLine(x1, y1, x2, y2, 3.0f);
        }
    }

    void drawMasterMeter(juce::Graphics& g)
    {
        g.setColour(juce::Colour(0xff1e1b18));
        g.fillRoundedRectangle(meterBounds.toFloat(), 4.0f);

        juce::Rectangle<int> clipRect(meterBounds.getX() + 4, meterBounds.getY() + 4, meterBounds.getWidth() - 8, 18);
        bool clipped = processor.masterClipped.load();
        g.setColour(clipped ? juce::Colours::red : juce::Colour(0xff4a1818));
        g.fillRoundedRectangle(clipRect.toFloat(), 2.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawText("CLIP", clipRect, juce::Justification::centred);

        float peak = processor.masterPeakLevel.load();
        float db = juce::Decibels::gainToDecibels(peak, -60.0f);
        float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);

        int barAreaTop = clipRect.getBottom() + 6;
        int barAreaHeight = meterBounds.getBottom() - barAreaTop - 6;
        int numSegments = 16;
        int segH = (barAreaHeight / numSegments) - 2;

        for (int i = 0; i < numSegments; ++i)
        {
            float thresh = (float)(i + 1) / (float)numSegments;
            int sy = meterBounds.getBottom() - 6 - (i + 1) * (segH + 2);
            juce::Rectangle<int> seg(meterBounds.getX() + 8, sy, meterBounds.getWidth() - 16, segH);

            if (norm >= thresh)
            {
                if (i >= 13)      g.setColour(juce::Colours::red);
                else if (i >= 10) g.setColour(juce::Colours::yellow);
                else              g.setColour(juce::Colour(0xff39d964));
            }
            else
            {
                g.setColour(juce::Colour(0xff2e2a25));
            }
            g.fillRect(seg);
        }
    }

    Portastudio424Processor& processor;
    TascamLookAndFeel tascamLook;

    juce::Slider gainKnobs[4], lowKnobs[4], lowMidKnobs[4], highMidKnobs[4], highKnobs[4];
    juce::Slider faders[4];
    juce::TextButton routeButtons[4];

    juce::Slider masterFader;
    juce::TextButton glueButton;
    juce::Rectangle<int> meterBounds;

    juce::Slider pitchKnob;
    juce::TextButton pitchResetBtn;
    juce::TextButton tapeTypeButtons[3];
    juce::TextButton dbxButton;

    std::unique_ptr<SliderAtt> gainAtt[4], lowAtt[4], lowMidAtt[4], highMidAtt[4], highAtt[4], faderAtt[4];
    std::unique_ptr<SliderAtt> masterFaderAtt, pitchAtt;
    std::unique_ptr<ButtonAtt> glueAtt, dbxAtt;

    float reelAngle = 0.0f;
};

Portastudio424Processor::Portastudio424Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Main Input",  juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain 1", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain 2", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain 3", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain 4", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output",     juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout Portastudio424Processor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    for (int ch = 1; ch <= 4; ++ch)
    {
        juce::String p = "ch" + juce::String(ch) + "_";
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "gain",    "Ch " + juce::String(ch) + " Gain",   -12.0f, 24.0f, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "low",     "Ch " + juce::String(ch) + " Low",    -15.0f, 15.0f, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "lowmid",  "Ch " + juce::String(ch) + " Lo-Mid", -15.0f, 15.0f, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "highmid", "Ch " + juce::String(ch) + " Hi-Mid", -15.0f, 15.0f, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "high",    "Ch " + juce::String(ch) + " High",   -15.0f, 15.0f, 0.0f));

        // Curva com skew de 2.2 para o fader ter resposta natural e baixar o volume rapidamente
        juce::NormalisableRange<float> faderRange(-60.0f, 6.0f, 0.1f, 2.2f);
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "fader", "Ch " + juce::String(ch) + " Fader", faderRange, 0.0f));

        int defaultSrc = (ch == 1) ? 0 : ch;
        params.push_back(std::make_unique<juce::AudioParameterInt>(p + "src", "Ch " + juce::String(ch) + " Source", 0, 5, defaultSrc));
    }

    juce::NormalisableRange<float> masterRange(-60.0f, 6.0f, 0.1f, 2.2f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>("master_fader", "Master Fader", masterRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("master_glue", "Master Glue", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("tape_pitch", "Tape Pitch", -12.0f, 12.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterInt>("tape_type", "Tape Type", 0, 2, 1));
    params.push_back(std::make_unique<juce::AudioParameterBool>("tape_dbx", "dbx Noise Reduction", false));

    return { params.begin(), params.end() };
}

bool Portastudio424Processor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void Portastudio424Processor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32)samplesPerBlock;
    spec.numChannels = 2;

    glueCompressor.prepare(spec);
    glueCompressor.setThreshold(-10.0f);
    glueCompressor.setRatio(3.0f);
    glueCompressor.setAttack(15.0f);
    glueCompressor.setRelease(120.0f);

    auto bumpCoeffs = Coeffs::makePeakFilter(sampleRate, 75.0, 1.1, juce::Decibels::decibelsToGain(2.2f));
    auto hissCoeffs = Coeffs::makeBandPass(sampleRate, 4500.0, 0.65);

    for (int side = 0; side < 2; ++side)
    {
        pitchShifter[side].prepare(sampleRate);
        wowFlutter[side].prepare(sampleRate);
        tapeToneFilter[side].reset();
        headBumpFilter[side].reset();
        hissBandFilter[side].reset();
        headBumpFilter[side].coefficients = bumpCoeffs;
        hissBandFilter[side].coefficients = hissCoeffs;
        hissPinkState[side] = 0.0f;
    }

    hissEnvFollower = 0.0f;
    prevTapeType = -1;

    for (int ch = 0; ch < 4; ++ch)
    {
        prevLow[ch] = -999.0f;
        prevLowMid[ch] = -999.0f;
        prevHighMid[ch] = -999.0f;
        prevHigh[ch] = -999.0f;

        for (int side = 0; side < 2; ++side)
        {
            eqLow[ch][side].reset();
            eqLowMid[ch][side].reset();
            eqHighMid[ch][side].reset();
            eqHigh[ch][side].reset();
        }
    }
}

void Portastudio424Processor::releaseResources() {}

void Portastudio424Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    int numSamples = buffer.getNumSamples();

    // Detecta quais barramentos (0=Main, 1..4=Sidechain 1..4) estao habilitados e recebendo audio
    int totalBuses = getBusCount(true);
    for (int b = 0; b < 5; ++b)
    {
        if (b < totalBuses)
        {
            auto* bus = getBus(true, b);
            bool enabled = (bus != nullptr && bus->isEnabled());
            busEnabledState[b].store(enabled);

            bool hasSig = false;
            if (enabled)
            {
                auto bBuf = getBusBuffer(buffer, true, b);
                for (int c = 0; c < bBuf.getNumChannels(); ++c)
                {
                    if (bBuf.getMagnitude(c, 0, numSamples) > 0.0001f)
                    {
                        hasSig = true;
                        break;
                    }
                }
            }
            busHasSignal[b].store(hasSig);
        }
        else
        {
            busEnabledState[b].store(false);
            busHasSignal[b].store(false);
        }
    }

    juce::AudioBuffer<float> mixBuffer(2, numSamples);
    mixBuffer.clear();

    int tapeType = (int)apvts.getRawParameterValue("tape_type")->load();
    bool dbxOn = apvts.getRawParameterValue("tape_dbx")->load() > 0.5f;

    float preDriveAmount  = (tapeType == 0) ? 1.55f : (tapeType == 1) ? 1.30f : 1.12f;
    float tapeBusDrive    = (tapeType == 0) ? 1.45f : (tapeType == 1) ? 1.25f : 1.10f;
    float hissBaseGain    = (tapeType == 0) ? 0.0022f : (tapeType == 1) ? 0.0013f : 0.0007f;
    float wowDepthSamples = (tapeType == 0) ? 1.8f : (tapeType == 1) ? 1.1f : 0.6f;

    // 1. Processa cada canal (Gain vermelho -> Saturação Pré -> EQ 4 Bandas -> Fader)
    for (int ch = 0; ch < 4; ++ch)
    {
        juce::String p = "ch" + juce::String(ch + 1) + "_";
        int srcBus = (int)apvts.getRawParameterValue(p + "src")->load();

        if (srcBus == 5 || srcBus >= totalBuses)
            continue;

        auto* bus = getBus(true, srcBus);
        if (bus == nullptr || !bus->isEnabled())
            continue;

        auto busBuffer = getBusBuffer(buffer, true, srcBus);
        if (busBuffer.getNumChannels() == 0)
            continue;

        float gainDb    = apvts.getRawParameterValue(p + "gain")->load();
        float lowDb     = apvts.getRawParameterValue(p + "low")->load();
        float lowMidDb  = apvts.getRawParameterValue(p + "lowmid")->load();
        float highMidDb = apvts.getRawParameterValue(p + "highmid")->load();
        float highDb    = apvts.getRawParameterValue(p + "high")->load();
        float faderDb   = apvts.getRawParameterValue(p + "fader")->load();

        float preGain   = juce::Decibels::decibelsToGain(gainDb);
        float faderGain = (faderDb <= -59.5f) ? 0.0f : juce::Decibels::decibelsToGain(faderDb);

        if (std::abs(lowDb - prevLow[ch]) > 0.001f)
        {
            auto c = Coeffs::makeLowShelf(currentSampleRate, 100.0, 0.707, juce::Decibels::decibelsToGain(lowDb));
            eqLow[ch][0].coefficients = c;
            eqLow[ch][1].coefficients = c;
            prevLow[ch] = lowDb;
        }
        if (std::abs(lowMidDb - prevLowMid[ch]) > 0.001f)
        {
            auto c = Coeffs::makePeakFilter(currentSampleRate, 400.0, 1.0, juce::Decibels::decibelsToGain(lowMidDb));
            eqLowMid[ch][0].coefficients = c;
            eqLowMid[ch][1].coefficients = c;
            prevLowMid[ch] = lowMidDb;
        }
        if (std::abs(highMidDb - prevHighMid[ch]) > 0.001f)
        {
            auto c = Coeffs::makePeakFilter(currentSampleRate, 2500.0, 1.0, juce::Decibels::decibelsToGain(highMidDb));
            eqHighMid[ch][0].coefficients = c;
            eqHighMid[ch][1].coefficients = c;
            prevHighMid[ch] = highMidDb;
        }
        if (std::abs(highDb - prevHigh[ch]) > 0.001f)
        {
            auto c = Coeffs::makeHighShelf(currentSampleRate, 8000.0, 0.707, juce::Decibels::decibelsToGain(highDb));
            eqHigh[ch][0].coefficients = c;
            eqHigh[ch][1].coefficients = c;
            prevHigh[ch] = highDb;
        }

        for (int side = 0; side < 2; ++side)
        {
            int inChan = juce::jmin(side, busBuffer.getNumChannels() - 1);
            const float* srcData = busBuffer.getReadPointer(inChan);
            float* dstData = mixBuffer.getWritePointer(side);

            for (int i = 0; i < numSamples; ++i)
            {
                float x = srcData[i] * preGain;
                float pos = std::tanh(x * preDriveAmount) / preDriveAmount;
                float neg = std::tanh(x * (preDriveAmount * 0.92f)) / (preDriveAmount * 0.92f);
                x = (x >= 0.0f) ? pos : neg;

                x = eqLow[ch][side].processSample(x);
                x = eqLowMid[ch][side].processSample(x);
                x = eqHighMid[ch][side].processSample(x);
                x = eqHigh[ch][side].processSample(x);

                dstData[i] += x * faderGain;
            }
        }
    }

    // 2. Soma magnética na fita: Head Bump + Saturação da fita + Tape Hiss (dbx OFF) + Wow/Flutter + Pitch
    if (tapeType != prevTapeType)
    {
        double cutoff = (tapeType == 0) ? 11000.0 : (tapeType == 1) ? 15000.0 : 18500.0;
        auto tapeCoeffs = Coeffs::makeLowPass(currentSampleRate, cutoff, 0.707);
        tapeToneFilter[0].coefficients = tapeCoeffs;
        tapeToneFilter[1].coefficients = tapeCoeffs;
        prevTapeType = tapeType;
    }

    float pitchSemitones = apvts.getRawParameterValue("tape_pitch")->load();

    for (int side = 0; side < 2; ++side)
    {
        float* data = mixBuffer.getWritePointer(side);

        for (int i = 0; i < numSamples; ++i)
        {
            float s = data[i];

            s = headBumpFilter[side].processSample(s);
            s = std::tanh(s * tapeBusDrive) / std::tanh(tapeBusDrive);

            if (!dbxOn)
            {
                float absS = std::abs(s);
                float coeff = (absS > hissEnvFollower) ? 0.01f : 0.0002f;
                hissEnvFollower += coeff * (absS - hissEnvFollower);

                float activity = juce::jlimit(0.0f, 1.0f, hissEnvFollower * 180.0f);
                float white = (noiseGen.nextFloat() * 2.0f - 1.0f);
                hissPinkState[side] = 0.85f * hissPinkState[side] + 0.15f * white;
                float shapedHiss = hissBandFilter[side].processSample(hissPinkState[side] * 1.8f);

                float hissDuck = 1.0f / (1.0f + hissEnvFollower * 1.5f);
                s += shapedHiss * hissBaseGain * activity * hissDuck;
            }

            s = tapeToneFilter[side].processSample(s);
            s = wowFlutter[side].processSample(s, wowDepthSamples);
            s = pitchShifter[side].processSample(s, pitchSemitones);

            data[i] = s;
        }
    }

    // 3. Compressor GLUE no Master
    bool glueOn = apvts.getRawParameterValue("master_glue")->load() > 0.5f;
    if (glueOn)
    {
        juce::dsp::AudioBlock<float> block(mixBuffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        glueCompressor.process(context);
        mixBuffer.applyGain(1.25f);
    }

    // 4. Master Fader + Medidor Peak/Clip
    float masterDb   = apvts.getRawParameterValue("master_fader")->load();
    float masterGain = (masterDb <= -59.5f) ? 0.0f : juce::Decibels::decibelsToGain(masterDb);
    mixBuffer.applyGain(masterGain);

    float blockPeak = 0.0f;
    for (int side = 0; side < 2; ++side)
    {
        blockPeak = juce::jmax(blockPeak, mixBuffer.getMagnitude(side, 0, numSamples));
        buffer.copyFrom(side, 0, mixBuffer, side, 0, numSamples);
    }

    masterPeakLevel.store(blockPeak);
    if (blockPeak >= 0.999f)
        masterClipped.store(true);
}

juce::AudioProcessorEditor* Portastudio424Processor::createEditor()
{
    return new Portastudio424Editor(*this);
}

void Portastudio424Processor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Portastudio424Processor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Portastudio424Processor();
}
