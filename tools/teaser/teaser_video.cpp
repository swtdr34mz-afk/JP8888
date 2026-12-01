/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The teaser's picture: the real panel (the plugin's own editor, no window), filmed by a moving camera at 1920 x 1080,
 * 30 fps, the knobs moving as the timeline says, the LCD showing what moves, the arpeggio's LEDs on the beat; the words
 * of each segment; the end card. Each segment is one file, encoded by ffmpeg as it is drawn.
 *   jp_teaser <out dir> [segment]      jp_teaser <out dir> still <t> [<t> ...]   (frames as PNG, to look at)                                                                                */
#include "../../src/PluginEditor.h"
#include "timeline.h"
#include "../../src/Theme.h"
#include <cstdio>
#include <iostream>

static const int OW = 1920, OH = 1080, FPS = 30;

static int presetIndex(const char *name)
{
    for (int i = 0; i < JP_NPRESETS; i++) if (juce::String(JP_PRESETS[i].name) == name) return i;
    return 1;
}

static void words(juce::Graphics &g, const tl_seg_t &s, double t)
{
    if (juce::String(s.head).isEmpty()) return;
    auto &F = jp_ui::Fonts::get();
    const double in = juce::jlimit(0.0, 1.0, (t - s.t0) / 0.28), out = juce::jlimit(0.0, 1.0, (s.t1 - t) / 0.18);
    const float a = (float)juce::jmin(tl_ease(in), out);
    const float slide = (float)(1.0 - tl_ease(in)) * -60.0f;
    /* a dark band behind them, so the words read over the panel */
    const bool right = s.wordsTop == 2;
    juce::ColourGradient band(juce::Colour(0xd8000000), right ? (float)OW : 0.0f, 0, juce::Colour(0x00000000), right ? (float)OW - 1100.0f : 1100.0f, 0, false);
    g.setGradientFill(band);
    g.setOpacity(a);
    g.fillRect(right ? OW - 1100 : 0, s.wordsTop ? 0 : OH - 330, 1100, 330);
    g.setOpacity(1.0f);
    auto hf = F.heading(92.0f).withExtraKerningFactor(0.05f);
    auto sf = F.print(34.0f).withExtraKerningFactor(0.03f);
    float hw = juce::GlyphArrangement::getStringWidth(hf, s.head), sw = juce::GlyphArrangement::getStringWidth(sf, s.sub);
    float x = right ? (float)OW - 96.0f - hw - slide : 96.0f + slide, y = s.wordsTop ? 170.0f : (float)OH - 150.0f;
    float sx = right ? (float)OW - 96.0f - sw - slide : x + 2.0f;
    g.setFont(hf);
    g.setColour(juce::Colours::black.withAlpha(0.5f * a)); g.drawSingleLineText(s.head, (int)x + 3, (int)y + 4);
    g.setColour(juce::Colours::white.withAlpha(a)); g.drawSingleLineText(s.head, (int)x, (int)y);
    float bw = juce::jmin(hw, 260.0f) * (float)tl_ease(in * 1.3);
    g.setColour(jp_theme::TITLE.withAlpha(a));
    g.fillRect(right ? x + hw - bw : x, y + 22.0f, bw, 6.0f);
    g.setFont(sf);
    g.setColour(juce::Colour(0xffe8e6dc).withAlpha(a)); g.drawSingleLineText(s.sub, (int)sx, (int)y + 76);
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String outDir = argc > 1 ? argv[1] : ".";
    int only = argc > 2 ? juce::String(argv[2]).getIntValue() : -1;
    JpProcessor proc;
    proc.uiPalette.store(0);
    JpEditor ed(proc);
    auto &shell = ed.getShell();
    shell.setTransform({});
    std::cerr << "painting the panel's face (2.5x)...\n";
    shell.panel.renderFaceNow(2.5f);
    juce::Image frame(juce::Image::RGB, OW, OH, false);
    std::vector<uint8_t> rgb((size_t)OW * OH * 3);

    const bool stills = argc > 2 && juce::String(argv[2]) == "still";
    std::vector<double> stillTimes;
    if (stills) { only = -1; for (int k = 3; k < argc; k++) stillTimes.push_back(juce::String(argv[k]).getDoubleValue()); }
    for (int si = 0; si < TL_NSEG; si++) {
        if (only >= 0 && si != only) continue;
        if (stills) {
            bool any = false;
            for (double st : stillTimes) if (st >= TL_SEGS[si].t0 && st < TL_SEGS[si].t1) any = true;
            if (!any) continue;
        }
        const auto &s = TL_SEGS[si];
        proc.setCurrentProgram(presetIndex(s.patch));
        shell.lastTouched = -1;
        juce::String tmp = outDir + "/seg" + juce::String(si) + ".tmp.mp4", fin = outDir + "/seg" + juce::String(si) + ".mp4";
        juce::String cmd = "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s " + juce::String(OW) + "x" + juce::String(OH) +
                           " -r " + juce::String(FPS) + " -i - -c:v libx264 -preset veryfast -crf 17 -pix_fmt yuv420p -r 30 " + tmp.quoted();
        FILE *pipe = stills ? nullptr : popen(cmd.toRawUTF8(), "w");
        if (!pipe && !stills) { std::cerr << "no ffmpeg\n"; return 1; }
        const long f0 = std::lround(s.t0 * FPS), f1 = std::lround(s.t1 * FPS);
        for (long fi = f0; fi < f1; fi++) {
            double t = (double)fi / FPS, x = (t - s.t0) / (s.t1 - s.t0);
            /* the knobs moving, the LCD showing the first of them */
            int p[3]; float v[3];
            int n = tl_moves(si, t, p, v);
            for (int k = 0; k < n; k++) proc.setValue(p[k], v[k]);
            if (n > 0) shell.touched(p[0]);
            /* the arpeggio's step (its LEDs, the ON key blinking) */
            if (proc.value(P_ARP_ON) > 0.5f) proc.arpStep.store((int)std::floor((t - s.t0) / (TL_BEAT / 4.0)) % 16);
            else proc.arpStep.store(-1);
            shell.panel.tick();
            /* the camera: from cam0 to cam1, eased; a breath of drift */
            double e = tl_ease(x);
            float cw = tl_lerp(s.cam0[2], s.cam1[2], e), cx = tl_lerp(s.cam0[0], s.cam1[0], e), cy = tl_lerp(s.cam0[1], s.cam1[1], e);
            cx += 4.0f * (float)std::sin(t * 0.9); cy += 3.0f * (float)std::cos(t * 0.7);
            float sc = (float)OW / cw;
            {
                juce::Graphics g(frame);
                g.fillAll(juce::Colour(0xff050506));
                {
                    juce::Graphics::ScopedSaveState ss(g);
                    g.addTransform(juce::AffineTransform::translation(-cx, -cy).scaled(sc));
                    shell.paintEntireComponent(g, true);
                }
                /* the end card: the panel dims, the name comes up */
                if (si == SEG_END) {
                    float d = (float)tl_ease((t - s.t0) / 0.8);
                    g.setColour(juce::Colours::black.withAlpha(0.72f * d)); g.fillAll();
                    auto &F = jp_ui::Fonts::get();
                    auto big = F.heading(230.0f).withExtraKerningFactor(0.04f);
                    float a = (float)tl_ease((t - s.t0 - 0.2) / 0.7);
                    float lift = (1.0f - a) * 30.0f;
                    g.setFont(big);
                    g.setColour(jp_theme::TITLE.withAlpha(a));
                    g.drawText("ACHTACHT", juce::Rectangle<float>(0, 300 + lift, (float)OW, 260), juce::Justification::centred);
                    g.setFont(F.print(40.0f).withExtraKerningFactor(0.12f));
                    g.setColour(juce::Colours::white.withAlpha(a));
                    g.drawText("SUPER SAWS, LAVENDER NIGHTS", juce::Rectangle<float>(0, 575 + lift, (float)OW, 60), juce::Justification::centred);
                    float b = (float)tl_ease((t - s.t0 - 0.9) / 0.6);
                    g.setFont(F.print(32.0f).withExtraKerningFactor(0.06f));
                    g.setColour(juce::Colour(0xffd9d6cc).withAlpha(b));
                    g.drawText("VST3  /  AU  /  LV2   -   Windows  /  Mac  /  Linux", juce::Rectangle<float>(0, 690, (float)OW, 50), juce::Justification::centred);
                    g.setColour(jp_theme::TITLE.withAlpha(b));
                    g.drawText("swtdr34mz-afk.github.io", juce::Rectangle<float>(0, 760, (float)OW, 50), juce::Justification::centred);
                } else {
                    words(g, s, t);
                }
                /* the drop: a flash on its first beat; the opening: up out of black; the end: down into it */
                if (si == SEG_DROP && t - s.t0 < 0.35) { g.setColour(juce::Colours::white.withAlpha((float)(0.85 * (1.0 - (t - s.t0) / 0.35)))); g.fillAll(); }
                if (t < 1.2) { g.setColour(juce::Colours::black.withAlpha((float)(1.0 - tl_ease(t / 1.2)))); g.fillAll(); }
                if (t > TL_LEN - 0.6) { g.setColour(juce::Colours::black.withAlpha((float)tl_ease((t - (TL_LEN - 0.6)) / 0.6))); g.fillAll(); }
                /* a little film: vignette */
                juce::ColourGradient vig(juce::Colour(0x00000000), OW * 0.5f, OH * 0.5f, juce::Colour(0x55000000), 0, 0, true);
                g.setGradientFill(vig); g.fillAll();
            }
            if (stills) {
                for (double st : stillTimes)
                    if (std::lround(st * FPS) == fi) {
                        juce::File f(outDir + "/still_" + juce::String(st, 2) + ".png");
                        f.deleteFile();
                        juce::FileOutputStream os(f);
                        juce::PNGImageFormat().writeImageToStream(frame, os);
                        std::cerr << "wrote " << f.getFullPathName() << "\n";
                    }
                continue;
            }
            {
                juce::Image::BitmapData bd(frame, juce::Image::BitmapData::readOnly);
                for (int y = 0; y < OH; y++)
                    for (int xx = 0; xx < OW; xx++) {
                        auto c = bd.getPixelColour(xx, y);
                        size_t o = ((size_t)y * OW + (size_t)xx) * 3;
                        rgb[o] = c.getRed(); rgb[o + 1] = c.getGreen(); rgb[o + 2] = c.getBlue();
                    }
            }
            fwrite(rgb.data(), 1, rgb.size(), pipe);
            if (fi % 30 == 0) std::cerr << "segment " << si << "  " << juce::String(t, 1) << " s\n";
        }
        if (stills) continue;
        int rc = pclose(pipe);
        if (rc != 0) { std::cerr << "ffmpeg failed\n"; return 1; }
        juce::File(tmp).moveFileTo(juce::File(fin));
    }
    return 0;
}
