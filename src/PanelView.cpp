/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The panel: a rack front in the spirit of the JP-8080, metallic blue lacquer with flake in it, white print, the
 * sections framed by printed lines. The coat, the print, the frames, the knobs' scales and the rack ears are one picture
 * (drawn again only when the window grows; under a section zoom the section is drawn again on its own, sharp); the
 * knobs, the keys, the LEDs and the LCD are drawn as they change. */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>

using namespace jp_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
const Colour C_COAT(0xff3b587d), C_PRINT(0xffeef2f6), C_SUB(0xffc3d0e0), C_LINE(0xd8e8eef5);
constexpr float EAR = 78.0f, X0 = EAR + 10.0f, X1 = PanelView::W - EAR - 10.0f;
constexpr float R1 = 22.0f, R2 = 416.0f, R3 = 810.0f, RH = 394.0f;
constexpr float KD = 78.0f, KB = 104.0f;         /* the knobs: most, the cutoff */
constexpr float LS = 21.0f;                      /* the print under the knobs and keys */
juce::Image *coatImg = nullptr;
float coatScale = 0;
} // namespace

void jp_ui::releasePanelImages() { delete coatImg; coatImg = nullptr; coatScale = 0; }

PanelView::PanelView(Shell &s) : vfd(s), shell(s)
{
    setSize((int)W, (int)H);
    build();
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
}
PanelView::~PanelView()
{
    abortUpgrade.store(true);
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
}

Knob *PanelView::knob(std::function<int()> t, const juce::String &label, float x, float y, float d, bool centreDot, int steps)
{
    auto *k = new Knob(shell, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); controls.push_back(k);
    int size = (int)(d + 30);
    place(k, { (int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size });
    dots.push_back({ { x, y }, d * 0.5f + 12.0f, steps, centreDot });
    if (label.isNotEmpty()) text(x, y + d * 0.5f + 31.0f, label, LS, C_PRINT);
    return k;
}

Button *PanelView::button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                          std::function<float()> lit, float labelSize)
{
    auto *b = new Button(name);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    place(b, { (int)std::lround(x - 50), (int)std::lround(y - 50), 100, 100 });
    b->onPress = std::move(press);
    b->lit = std::move(lit);
    if (label.isNotEmpty()) text(x, y + Button::KEY_DY + Button::KH * 0.5f + 31.0f, label, labelSize, C_PRINT);
    return b;
}

LedList *PanelView::leds(int p, juce::StringArray names, float x, float y, float w, float row)
{
    auto *l = new LedList(shell, p, std::move(names), row);
    owned.emplace_back(l); addAndMakeVisible(l); controls.push_back(l);
    place(l, { (int)std::lround(x), (int)std::lround(y), (int)std::lround(w), (int)std::lround(row * (float)l->names.size()) });
    return l;
}

void PanelView::section(juce::Rectangle<float> r, const juce::String &name, float size, bool shaded)
{
    frames.push_back({ r, shaded ? 1 : 0 });
    if (name.isEmpty()) return;
    float tx = r.getX() + (shaded ? 16.0f : 20.0f), ty = r.getY() + (shaded ? 26.0f : 44.0f);
    text(tx, ty, name, size, shaded ? C_SUB : C_PRINT, 0, !shaded, shaded ? 0.03f : 0.06f);
    if (!shaded) {
        /* (its name: where a click zooms - and room for the magnifier after it) */
        auto tab = szoom::tabFor(name, Fonts::get().heading(size).withExtraKerningFactor(0.06f), tx, ty - size * 0.82f, size * 1.05f);
        sections.push_back({ r, tab, name });
    }
}

std::vector<szoom::Section> PanelView::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (auto &x : sections) v.push_back({ x.r, x.title });
    return v;
}

juce::Rectangle<float> PanelView::sectionArea(const juce::String &name) const
{
    for (auto &x : sections) if (x.name.equalsIgnoreCase(name)) return x.r;
    return {};
}

/* ----------------------------------------------------------------------------------- layout --- */
void PanelView::build()
{
    auto &S = shell;
    auto &P = S.proc;
    auto onoff = [&P](int p) { return [&P, p] { return P.value(p) > 0.5f ? 1.0f : 0.0f; }; };
    auto toggle = [&S, &P](int p) {
        return [&S, &P, p] {
            auto *par = P.param(p);
            par->beginChangeGesture(); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); par->endChangeGesture();
            S.touched(p);
        };
    };
    auto setTo = [&S, &P](int p, float v) {
        return [&S, &P, p, v] { auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, v); par->endChangeGesture(); S.touched(p); };
    };
    auto isVal = [&P](int p, int v) { return [&P, p, v] { return (int)std::lround(P.value(p)) == v ? 1.0f : 0.0f; }; };
    /* a key that steps a choice round (its LEDs show which) */
    auto stepper = [&S, &P](int p) {
        return [&S, &P, p] {
            int n = (int)jp_param_max(p) + 1, v = ((int)std::lround(P.value(p)) + 1) % n;
            auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, (float)v); par->endChangeGesture(); S.touched(p);
        };
    };
    /* a tempo key: off, or the division chosen last (the VALUE dial picks another while the LCD shows it) */
    auto syncKey = [&S, &P](int p, int def) {
        return [&S, &P, p, def] {
            auto *par = P.param(p);
            int now = (int)std::lround(P.value(p));
            par->beginChangeGesture(); P.setValue(p, now > 0 ? 0.0f : (float)def); par->endChangeGesture();
            S.touched(p);
        };
    };
    auto withParam = [](Button *b, int p) { b->param = [p] { return p; }; return b; };

    /* ================================================================ row 1: LFO 1, LFO 2, OSC 1, OSC 2, OSC COMMON */
    {
        float x = X0, y = R1;
        section({ x, y, 300, RH }, "LFO 1");
        leds(P_L1_WAVE, { "tri", "saw", "square", "s&h" }, x + 24, y + 76, 140, 36);
        withParam(button("lfo1 wave", x + 62, y + 300, "wave", stepper(P_L1_WAVE), [] { return 0.0f; }), P_L1_WAVE);
        withParam(button("lfo1 sync", x + 145, y + 300, "tempo", syncKey(P_L1_SYNC, 9), [&P] { return P.value(P_L1_SYNC) > 0.5f ? 1.0f : 0.0f; }), P_L1_SYNC);
        knob([] { return P_L1_RATE; }, "rate", x + 232, y + 132, KD);
        knob([] { return P_L1_FADE; }, "fade", x + 232, y + 290, KD);

        x += 300;
        section({ x, y, 290, RH }, "LFO 2");
        knob([] { return P_L2_RATE; }, "rate", x + 82, y + 132, KD);
        knob([&S] { return S.lfo2Target(); }, "depth", x + 82, y + 290, KD, true);
        const char *dn[3] = { "pitch", "filter", "amp" };
        for (int k = 0; k < 3; k++) {
            float by = y + 116 + (float)k * 92;
            button(juce::String("lfo2 ") + dn[k], x + 182, by, {}, [&S, k] { S.lfo2Dst = k; S.touched(S.lfo2Target()); }, [&S, &P, k] {
                if (S.lfo2Dst == k) return 1.0f;
                /* (a destination in use, dimly) */
                int p = k == 0 ? P_L2_PITCH : k == 1 ? P_L2_FILTER : P_L2_AMP;
                return jp_u127(P.value(p)) != 64 ? 0.22f : 0.0f;
            });
            text(x + 182, by + Button::KEY_DY + Button::KH * 0.5f + 28.0f, dn[k], 19.0f, C_PRINT);
        }

        x += 290;
        section({ x, y, 400, RH }, "OSC 1");
        leds(P_O1_WAVE, { "super saw", "tri mod", "noise", "feedback", "square", "saw", "triangle" }, x + 24, y + 66, 172, 37);
        withParam(button("osc1 wave", x + 232, y + 300, "wave", stepper(P_O1_WAVE), [] { return 0.0f; }), P_O1_WAVE);
        knob([] { return P_O1_C1; }, "ctrl 1", x + 325, y + 132, KD);
        knob([] { return P_O1_C2; }, "ctrl 2", x + 325, y + 290, KD);

        x += 400;
        section({ x, y, 530, RH }, "OSC 2");
        leds(P_O2_WAVE, { "square", "saw", "triangle", "noise" }, x + 24, y + 76, 150, 36);
        withParam(button("osc2 wave", x + 62, y + 300, "wave", stepper(P_O2_WAVE), [] { return 0.0f; }), P_O2_WAVE);
        withParam(button("osc2 sync", x + 150, y + 300, "sync", toggle(P_O2_SYNC), onoff(P_O2_SYNC)), P_O2_SYNC);
        knob([] { return P_O2_RANGE; }, "range", x + 290, y + 132, KD, true);
        knob([] { return P_O2_FINE; }, "fine", x + 440, y + 132, KD, true);
        knob([] { return P_O2_C1; }, "ctrl 1", x + 290, y + 290, KD);
        knob([] { return P_O2_C2; }, "ctrl 2", x + 440, y + 290, KD);

        x += 530;
        section({ x, y, X1 - x, RH }, "OSC COMMON");
        knob([] { return P_BALANCE; }, "balance", x + 92, y + 128, KD, true);
        knob([] { return P_XMOD; }, "x-mod", x + 252, y + 128, KD);
        knob([] { return P_P_LFO1; }, "lfo 1 depth", x + 412, y + 128, KD, true);
        knob([] { return P_SHIFT; }, "osc shift", x + 586, y + 128, KD, true, 5);
        section({ x + 12, y + 216, 492, RH - 228 }, "pitch envelope", 19.0f, true);
        knob([] { return P_P_A; }, "attack", x + 92, y + 304, KD);
        knob([] { return P_P_D; }, "decay", x + 252, y + 304, KD);
        knob([] { return P_P_ENV; }, "depth", x + 412, y + 304, KD, true);
        withParam(button("ring", x + 586, y + 300, "ring", toggle(P_RING), onoff(P_RING)), P_RING);
    }

    /* ================================================================ row 2: FILTER, AMP, EFFECTS */
    {
        float x = X0, y = R2;
        section({ x, y, 1000, RH }, "FILTER");
        const char *ft[3] = { "hpf", "bpf", "lpf" };
        for (int k = 0; k < 3; k++) {
            float by = y + 118 + (float)k * 92;
            withParam(button(juce::String("filter ") + ft[k], x + 62, by, {}, setTo(P_F_TYPE, (float)k), isVal(P_F_TYPE, k)), P_F_TYPE);
            text(x + 100, by + 14.0f, ft[k], LS, C_PRINT, 0);
        }
        const char *fs[2] = { "-12 dB", "-24 dB" };
        for (int k = 0; k < 2; k++) {
            float by = y + 118 + (float)k * 92;
            withParam(button(juce::String("slope ") + fs[k], x + 196, by, {}, setTo(P_F_SLOPE, (float)k), isVal(P_F_SLOPE, k)), P_F_SLOPE);
            text(x + 234, by + 14.0f, fs[k], LS, C_PRINT, 0);
        }
        knob([] { return P_F_CUT; }, "cutoff", x + 400, y + 142, KB);
        knob([] { return P_F_RES; }, "resonance", x + 545, y + 142, KD);
        knob([] { return P_F_KEY; }, "key follow", x + 690, y + 142, KD, true);
        knob([] { return P_F_LFO1; }, "lfo 1 depth", x + 400, y + 300, KD, true);
        knob([] { return P_F_ENV; }, "env depth", x + 545, y + 300, KD, true);
        knob([] { return P_F_VEL; }, "velocity", x + 690, y + 300, KD);
        section({ x + 756, y + 14, 240, RH - 26 }, "envelope", 19.0f, true);
        knob([] { return P_F_A; }, "attack", x + 826, y + 142, KD);
        knob([] { return P_F_D; }, "decay", x + 936, y + 142, KD);
        knob([] { return P_F_S; }, "sustain", x + 826, y + 300, KD);
        knob([] { return P_F_R; }, "release", x + 936, y + 300, KD);

        x += 1000;
        section({ x, y, 620, RH }, "AMP");
        knob([] { return P_A_LEVEL; }, "level", x + 92, y + 142, KD);
        knob([] { return P_A_VEL; }, "velocity", x + 236, y + 142, KD);
        knob([] { return P_A_LFO1; }, "lfo 1 depth", x + 92, y + 300, KD, true);
        section({ x + 320, y + 14, 288, RH - 26 }, "envelope", 19.0f, true);
        knob([] { return P_A_A; }, "attack", x + 396, y + 142, KD);
        knob([] { return P_A_D; }, "decay", x + 534, y + 142, KD);
        knob([] { return P_A_S; }, "sustain", x + 396, y + 300, KD);
        knob([] { return P_A_R; }, "release", x + 534, y + 300, KD);

        x += 620;
        section({ x, y, X1 - x, RH }, "EFFECTS");
        section({ x + 12, y + 52, 200, RH - 64 }, "tone", 19.0f, true);
        knob([] { return P_BASS; }, "bass", x + 112, y + 142, KD, true);
        knob([] { return P_TREBLE; }, "treble", x + 112, y + 300, KD, true);
        section({ x + 222, y + 52, X1 - x - 234, RH - 64 }, "multi-fx", 19.0f, true);
        knob([] { return P_MFX_TYPE; }, "type", x + 300, y + 142, KD, false, NMFX);
        knob([] { return P_MFX_LEVEL; }, "level", x + 300, y + 300, KD);
        /* (the thirteen effects printed by the type knob: which is which at a glance) */
        const char *mn[NMFX] = { "chorus slow", "chorus mid", "chorus fast", "chorus clear", "flanger slow", "flanger deep",
                                 "flanger fast", "deep phasing", "jet phasing", "twisting", "freeze 1", "freeze 2", "distortion" };
        leds(P_MFX_TYPE, juce::StringArray(mn, NMFX), x + 372, y + 80, 200, 22.0f);
    }

    /* ================================================================ row 3: DELAY, VOICE, ARPEGGIO, PATCH */
    {
        float x = X0, y = R3;
        section({ x, y, 560, RH }, "DELAY");
        knob([] { return P_DLY_TIME; }, "time", x + 92, y + 142, KD);
        knob([] { return P_DLY_FB; }, "feedback", x + 236, y + 142, KD);
        knob([] { return P_DLY_LEVEL; }, "level", x + 92, y + 300, KD);
        withParam(button("delay sync", x + 236, y + 300, "tempo", syncKey(P_DLY_SYNC, 8), [&P] { return P.value(P_DLY_SYNC) > 0.5f ? 1.0f : 0.0f; }), P_DLY_SYNC);
        leds(P_DLY_TYPE, { "pan L>R", "pan R>L", "pan short", "pan long", "mono short", "mono long" }, x + 336, y + 82, 200, 36);
        withParam(button("delay type", x + 390, y + 340, {}, stepper(P_DLY_TYPE), [] { return 0.0f; }), P_DLY_TYPE);
        text(x + 428, y + 354, "type", LS, C_PRINT, 0);

        x += 560;
        section({ x, y, 560, RH }, "VOICE");
        withParam(button("mono", x + 62, y + 132, "mono", toggle(P_MONO), onoff(P_MONO)), P_MONO);
        withParam(button("legato", x + 168, y + 132, "legato", toggle(P_LEGATO), onoff(P_LEGATO)), P_LEGATO);
        withParam(button("unison", x + 62, y + 290, "unison", toggle(P_UNISON), onoff(P_UNISON)), P_UNISON);
        withParam(button("porta", x + 168, y + 290, "porta", toggle(P_PORTA), onoff(P_PORTA)), P_PORTA);
        knob([] { return P_BEND; }, "bend range", x + 318, y + 132, KD, false, 25);
        knob([] { return P_VOLUME; }, "volume", x + 472, y + 132, KD);
        knob([] { return P_UNI_DETUNE; }, "detune", x + 318, y + 290, KD);
        knob([] { return P_PORTA_TIME; }, "porta time", x + 472, y + 290, KD);

        x += 560;
        section({ x, y, 560, RH }, "ARPEGGIO");
        withParam(button("arp on", x + 62, y + 132, "on", toggle(P_ARP_ON), [&P] {
            if (P.value(P_ARP_ON) < 0.5f) return 0.0f;
            /* (playing: it blinks on the beat) */
            int st = P.arpStep.load();
            return st < 0 || (st & 1) == 0 ? 1.0f : 0.45f;
        }), P_ARP_ON);
        withParam(button("arp hold", x + 168, y + 132, "hold", toggle(P_ARP_HOLD), onoff(P_ARP_HOLD)), P_ARP_HOLD);
        withParam(button("arp sync", x + 62, y + 290, "host sync", toggle(P_ARP_SYNC), onoff(P_ARP_SYNC), 19.0f), P_ARP_SYNC);
        knob([] { return P_ARP_MODE; }, "mode", x + 318, y + 132, KD, false, NAM);
        knob([] { return P_ARP_RANGE; }, "range", x + 472, y + 132, KD, false, 4);
        knob([] { return P_ARP_BEAT; }, "beat", x + 318, y + 290, KD, false, JP_NBEAT);
        knob([] { return P_ARP_TEMPO; }, "tempo", x + 472, y + 290, KD);

        x += 560;
        section({ x, y, X1 - x, RH }, "PATCH");
        addAndMakeVisible(vfd);
        place(&vfd, { (int)(x + 30), (int)(y + 72), 372, 116 });
        frames.push_back({ { x + 20, y + 62, 392, 136 }, 2 });
        {
            auto *dial = new DataKnob(S, 84);
            owned.emplace_back(dial);
            addAndMakeVisible(dial);
            place(dial, { (int)(x + 474 - 57), (int)(y + 128 - 57), 114, 114 });
            dots.push_back({ { x + 474, y + 128 }, 84 * 0.5f + 12.0f, -1, false });
            text(x + 474, y + 128 + 42 + 31, "value", LS, C_PRINT);
        }
        const char *pk[5] = { "dec", "inc", "write", "compare", "faders" };
        for (int k = 0; k < 5; k++) {
            float bx = x + 62 + (float)k * 102, by = y + 284;
            std::function<void()> f;
            std::function<float()> l = [] { return 0.0f; };
            switch (k) {
            case 0: f = [&S] { S.stepPatch(-1); }; break;
            case 1: f = [&S] { S.stepPatch(1); }; break;
            case 2: f = [&S] { S.startWrite(); }; break;
            case 3: f = [&S, &P] { P.toggleCompare(); S.lastTouched = -1; S.message.clear(); }; l = [&P] { return P.comparing ? 1.0f : 0.0f; }; break;
            default: f = [&S] { S.setPalette(!S.paletteOpen()); }; l = [&S] { return S.paletteOpen() ? 1.0f : 0.0f; }; break;
            }
            button(juce::String("patch ") + pk[k], bx, by, pk[k], f, l, 19.0f);
        }
        /* the name, its line, the maker's plaque */
        text(x + 22, y + 380, "JP8888", 30.0f, C_PRINT, 0, true, 0.08f);
        text(x + 172, y + 378, "analog modeling synthesizer", 16.0f, C_SUB, 0, false, 0.06f);
        plaque = { X1 - 70, y + 368 };
    }
    /* (the sections' outer frame) */
    frames.push_back({ { X0, R1, X1 - X0, R3 + RH - R1 }, 3 });
}

/* the rectangles the print and the parts take (the overlap check) */
std::vector<PanelView::Box> PanelView::boxes() const
{
    std::vector<Box> v;
    auto &F = Fonts::get();
    for (auto &t : texts) {
        auto font = (t.bold ? F.heading(t.size) : F.print(t.size)).withExtraKerningFactor(t.kern);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        float x = t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x;
        v.push_back({ { x, t.at.y - font.getAscent() * 0.78f, w, font.getAscent() * 0.78f + font.getDescent() * 0.6f }, "print '" + t.s + "'", 0 });
    }
    for (auto *c : controls) {
        if (auto *k = dynamic_cast<Knob *>(c)) {
            auto ctr = k->getBounds().toFloat().getCentre();
            float r = k->diameter * 0.5f + 15.0f;
            v.push_back({ { ctr.x - r, ctr.y - r, r * 2, r * 2 }, "knob " + k->label, 1 });
        } else if (auto *l = dynamic_cast<LedList *>(c)) {
            auto f = Fonts::get().print(18.0f);
            float w = 0;
            for (auto &n : l->names) w = juce::jmax(w, juce::GlyphArrangement::getStringWidth(f, n));
            auto b = l->getBounds().toFloat();
            v.push_back({ b.withWidth(26.0f + w), "leds " + l->names[0], 1 });
        }
    }
    for (auto *b : buttons) {
        auto c = b->getBounds().toFloat().getCentre();
        v.push_back({ { c.x - Button::KW * 0.5f - 3, c.y + Button::LED_DY - 6, Button::KW + 6, Button::KEY_DY + Button::KH * 0.5f + 3 - (Button::LED_DY - 6) }, "key " + b->name, 1 });
    }
    v.push_back({ vfd.getBounds().toFloat().expanded(10.0f), "the LCD", 1 });
    for (auto &f : frames) if (f.kind != 2) v.push_back({ f.r, "frame", 2 });
    return v;
}

/* --------------------------------------------------------------------------------- the face --- */
static juce::Image makeCoat(float s, const std::atomic<bool> *abort, juce::Rectangle<float> part = {})
{
    /* where hands go: the cutoff, the patch keys and VALUE, OSC 1's knobs, the delay; fingerprints near them, never on a
       knob (the knobs are drawn over the coat) */
    std::vector<juce::Rectangle<float>> wear = { { 440, 470, 220, 200 }, { 1800, 1040, 460, 120 }, { 2180, 880, 120, 120 }, { 960, 90, 120, 260 },
                                                 { 120, 900, 260, 200 } };
    std::vector<jp_art::Print> prints = { { { 560, 610 }, 8.5f, 0.4f, 11 }, { { 2050, 1150 }, 8.0f, -0.3f, 12 }, { { 1060, 230 }, 8.0f, 1.2f, 13 },
                                          { { 2250, 960 }, 8.5f, 0.1f, 14 }, { { 230, 1060 }, 8.0f, -0.6f, 16 }, { { 1470, 700 }, 9.0f, 0.8f, 15 } };
    return jp_art::paint((int)PanelView::W, (int)PanelView::H, s, C_COAT, 0x8080u, jp_art::LAMP, wear, prints, abort, 0.85f, 0.3f, part);
}

void PanelView::composeFace(float s)
{
    faceScale = s;
    face = juce::Image(juce::Image::ARGB, (int)std::lround(W * s), (int)std::lround(H * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg, *coatImg, { 0, 0, W, H });
}

void PanelView::renderFaceNow(float s)
{
    if (coatImg == nullptr || coatScale < s - 0.01f) { delete coatImg; coatImg = new juce::Image(makeCoat(s, nullptr)); coatScale = s; }
    composeFace(s);
}

void PanelView::startUpgrade(float s)
{
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
    upgrading = true;
    upgradedScale = s;
    upgrader = std::thread([this, s] {
        auto *im = new juce::Image(makeCoat(s, &abortUpgrade));
        if (abortUpgrade.load() || !im->isValid()) { delete im; return; }
        delete upgraded.exchange(im);
    });
}

/* (on the message thread, from tick: the finer picture, when the thread has it) */
void PanelView::takeUpgrade()
{
    auto *im = upgraded.exchange(nullptr);
    if (im == nullptr) return;
    if (upgrader.joinable()) upgrader.join();
    const float s = upgradedScale;
    if (s > coatScale) { delete coatImg; coatImg = new juce::Image(*im); coatScale = s; }
    delete im;
    upgrading = false;
    composeFace(coatScale);
    repaint();
}

void PanelView::paintFace(juce::Graphics &g, const juce::Image &coat, juce::Rectangle<float> coatArea)
{
    auto &F = Fonts::get();
    g.fillAll(Colour(0xff0a0a0b));
    juce::Path panelShape;
    panelShape.addRoundedRectangle(2.0f, 2.0f, W - 4.0f, H - 6.0f, 7.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(panelShape);
        g.drawImage(coat, coatArea, juce::RectanglePlacement::stretchToFit);
    }
    /* the edge of the panel: rolled, light along the top, dark under */
    g.setColour(Colour(0x55f0f6ff)); g.drawLine(10, 3.2f, W - 10, 3.2f, 1.2f);
    g.setColour(Colour(0x90000000)); g.strokePath(panelShape, juce::PathStrokeType(1.6f));
    g.setColour(Colour(0x40000000)); g.drawLine(10, H - 5.0f, W - 10, H - 5.0f, 2.0f);

    /* the shaded sub-panels (a darker print), the LCD's window */
    for (auto &f : frames) {
        if (f.kind == 1) {
            g.setColour(Colour(0x1c000814)); g.fillRoundedRectangle(f.r, 6.0f);
            g.setColour(Colour(0x40e8eef5)); g.drawRoundedRectangle(f.r, 6.0f, 1.2f);
        } else if (f.kind == 2) {
            jp_art::recess(g, f.r, 5.0f, 5.0f);
            g.setColour(Colour(0xff06080b)); g.fillRoundedRectangle(f.r, 5.0f);
            g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(f.r.expanded(1.0f), 6.0f, 0.8f);
        }
    }
    /* the sections: printed white lines, the paint a hair thicker in places (screen print) */
    for (auto &f : frames) {
        if (f.kind != 0 && f.kind != 3) continue;
        auto r = f.r;
        g.setColour(Colour(0x30000000)); g.drawRect(r.translated(0.6f, 0.9f), f.kind == 3 ? 3.0f : 2.2f);
        g.setColour(C_LINE); g.drawRect(r, f.kind == 3 ? 3.0f : 2.2f);
    }
    for (auto &l : lines) { g.setColour(l.c); g.drawLine(l.l, l.w); }
    /* the knobs' scales: eleven dots (a choice: one for each), a bigger one at the middle of a bipolar knob */
    for (auto &d : dots) {
        int n = d.steps > 1 && d.steps <= 16 ? d.steps : 11;
        if (d.steps < 0) n = 0;
        for (int q = 0; q < n; q++) {
            float t = n > 1 ? (float)q / (float)(n - 1) : 0.5f;
            float a = (-0.75f + 1.5f * t) * PI;
            float x = d.c.x + std::sin(a) * d.r, y = d.c.y - std::cos(a) * d.r;
            bool mid = d.centre && n == 11 && q == 5;
            float rr = mid ? 3.8f : (q == 0 || q == n - 1) ? 3.0f : 2.3f;
            g.setColour(Colour(0x30000000)); g.fillEllipse(x - rr + 0.5f, y - rr + 0.7f, rr * 2, rr * 2);
            g.setColour(C_PRINT.withAlpha(0.92f)); g.fillEllipse(x - rr, y - rr, rr * 2, rr * 2);
        }
    }
    /* the print: white ink on the lacquer, a hair of shadow */
    for (auto &t : texts) {
        auto font = (t.bold ? F.heading(t.size) : F.print(t.size)).withExtraKerningFactor(t.kern);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        float x = t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x;
        g.setFont(font);
        g.setColour(Colour(0x40000000));
        g.drawSingleLineText(t.s, (int)std::lround(x + 0.6f), (int)std::lround(t.at.y + 0.8f));
        g.setColour(t.c);
        g.drawSingleLineText(t.s, (int)std::lround(x), (int)std::lround(t.at.y));
    }
    /* the rack ears: slots each side, a screw in two of them, the scratches screws leave */
    for (int side = 0; side < 2; side++) {
        float x = side ? W - EAR * 0.5f : EAR * 0.5f;
        for (float y : { 130.0f, 615.0f, 1100.0f }) jp_art::rackSlot(g, { x - 24, y - 14, 48, 28 });
    }
    jp_art::rackScrew(g, { EAR * 0.5f - 6, 130 }, 11.0f, 0xA11u);
    jp_art::rackScrew(g, { W - EAR * 0.5f + 5, 1100 }, 11.0f, 0xA12u);
    jp_art::scratch(g, { 22, 114 }, -0.25f, 26, 0.3f, 0.55f, 0x51u);
    jp_art::scratch(g, { 28, 152 }, 0.15f, 18, -0.2f, 0.35f, 0x52u);
    jp_art::scratch(g, { W - 66, 1082 }, 0.4f, 22, 0.2f, 0.5f, 0x53u);
    jp_art::scratch(g, { W - 50, 1128 }, -0.1f, 16, 0.1f, 0.3f, 0x54u);
    jp_art::scratch(g, { 1240, H - 12 }, 0.02f, 34, 0.1f, 0.3f, 0x55u);
    /* the maker's plaque */
    if (tag.isValid()) {
        float pw = 116.0f, ph = pw * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth());
        auto r = juce::Rectangle<float>(pw, ph).withCentre(plaque);
        jp_art::recess(g, r.expanded(3), 3.0f, 3.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r.expanded(3), 3.0f);
        g.drawImage(tag, r);
        g.setColour(Colour(0x16ffffff)); g.fillRect(r.withHeight(r.getHeight() * 0.3f));
    }
}

void PanelView::paint(juce::Graphics &g)
{
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    /* (under a zoom the whole picture stays about the size it has without it; the section is drawn sharp below) */
    const float full = sharp.fullCapped(density, W, H, 24.0f);
    const float need = juce::jlimit(1.0f, 2.5f, std::ceil(full * 2.0f) / 2.0f);
    if (!face.isValid()) {
        float s0 = juce::jmin(need, 1.0f);
        if (coatImg == nullptr || coatScale < s0 - 0.01f) { delete coatImg; coatImg = new juce::Image(makeCoat(s0, nullptr)); coatScale = s0; }
        composeFace(coatScale);
    }
    if (need > faceScale + 0.01f && !upgrading && !sharp.moving) {
        if (coatScale >= need - 0.01f) composeFace(coatScale);
        else startUpgrade(need);
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, W, H), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, density, faceScale, [this](juce::Graphics &zg, float zd) {
        /* the shown section's coat made anew at its size (the grain, the oil, the dust where they are on the whole) */
        auto part = sharp.r.expanded(4.0f).getIntersection({ 0, 0, W, H });
        auto coat = makeCoat(juce::jmin(zd, 3.5f), nullptr, part);
        paintFace(zg, coat, part);
    });
}

void PanelView::tick()
{
    takeUpgrade();
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) b->refresh();
    vfd.refresh();
}
