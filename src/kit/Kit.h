// The shared Studio 87 window kit: looks, fonts, knobs, buttons, dialogs, menus, info bubbles, presets.
// Everything is drawn at a fixed design size and scaled as one picture, so text never lands in the wrong place.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

namespace kit
{
using juce::Colour; using juce::Graphics; using juce::String; using RF = juce::Rectangle<float>; using RI = juce::Rectangle<int>;

struct Look
{
    const char* name; Colour pg, pn, pn2, dsp, ln, tx, cap, ttl, acc, val, selbg, selbd, out, pre, clip, knob, rem;
};
inline const std::array<Look, 3>& looks()
{
    auto c = [](juce::uint32 v) { return Colour(0xff000000u | v); };
    static const std::array<Look, 3> l { {
        { "Neon Navy", c(0x161638), c(0x1c1c4a), c(0x2C2C62), c(0x05060d), c(0x3b4180), c(0xe8e6e1), c(0x6CC9F5), c(0xE1CBF4), c(0xFFA600), c(0xFFD100), c(0x3a2f10), c(0xFFA600), c(0x02EBBA), c(0x6CC9F5), c(0xFF1383), c(0xFFA600), c(0xFF7BB1) },
        { "Purple Soda Pop", c(0x0b0b0d), c(0x15161a), c(0x1c1d22), c(0x06080a), c(0x2b2d34), c(0xf4f5f7), c(0x02EBBA), c(0xE1CBF4), c(0xA43DFF), c(0xFFD100), c(0x241238), c(0xCD92FE), c(0x02EBBA), c(0xA43DFF), c(0xFF1383), c(0x02EBBA), c(0xFF7BB1) },
        { "PurrOne Charcoal", c(0x1a1a1a), c(0x232323), c(0x2d2d2d), c(0x0c0c0c), c(0x3d3d3d), c(0xf2f2f2), c(0xBDF9EB), c(0xffffff), c(0xFFD100), c(0xFFD100), c(0x3a3410), c(0xFFD100), c(0xf4f4f4), c(0x8d8d8d), c(0xFF1383), c(0xf2f2f2), c(0xFF7BB1) } } };
    return l;
}
struct Fonts { juce::Typeface::Ptr med, semi, bold, mono; };
Fonts& fonts();                                              // filled by the plugin from its BinaryData
inline juce::Font fBold(float h, float sp = .05f) { return juce::Font(juce::FontOptions(fonts().bold).withHeight(h * 1.2f)).withExtraKerningFactor(sp); }
inline juce::Font fSemi(float h, float sp = .02f) { return juce::Font(juce::FontOptions(fonts().semi).withHeight(h * 1.2f)).withExtraKerningFactor(sp); }
inline juce::Font fMed(float h) { return juce::Font(juce::FontOptions(fonts().med).withHeight(h * 1.2f)); }
inline juce::Font fMono(float h) { return juce::Font(juce::FontOptions(fonts().mono).withHeight(h * 1.32f)); }

/** What every part of a window shares. */
struct Ui
{
    int look = 1; bool tips = true, power = false;
    juce::uint32 caption = 0;      // the product's own colour for knob names in the default look, 0: as the look says
    const Look& L() const { const int i = juce::jlimit(0, 2, look); if (i == 1 && caption) { cur = looks()[1]; cur.cap = Colour(caption); return cur; } return looks()[(size_t) i]; }
private:
    mutable Look cur = looks()[1];
};

inline void panelBox(Graphics& g, RF r, const Look& L) { r = r.reduced(.5f); g.setColour(L.pn); g.fillRoundedRectangle(r, 6); g.setColour(L.ln); g.drawRoundedRectangle(r, 6, 1); }
inline void screenBox(Graphics& g, RF r, const Look& L) { r = r.reduced(.5f); g.setColour(L.dsp); g.fillRoundedRectangle(r, 4); g.setColour(L.ln); g.drawRoundedRectangle(r, 4, 1); }

class Btn : public juce::Button
{
public:
    Btn(Ui& u, const String& t, const String& tip = {}) : juce::Button(t), ui(u), text(t) { setTooltip(tip); setTitle(t); setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    Ui& ui; String text; float h = 12; bool plain = false, leftAligned = false, screen = false;      // screen: a dark read-out with a yellow value
    int fit(int pad = 9) const { return juce::roundToInt(juce::GlyphArrangement::getStringWidth(fBold(h), text.toUpperCase())) + 2 * pad; }
    void paintButton(Graphics& g, bool hi, bool down) override
    {
        const auto& L = ui.L(); const auto r = getLocalBounds().toFloat().reduced(.5f); const bool on = getToggleState();
        if (screen) { g.setColour(L.dsp); g.fillRoundedRectangle(r, 4); g.setColour(hi ? L.selbd : L.ln); g.drawRoundedRectangle(r, 4, 1); g.setColour(L.val); g.setFont(fBold(h, .02f)); g.drawText(text, getLocalBounds().reduced(4, 0), juce::Justification::centred, true); return; }
        if (! plain || on || hi) { g.setColour(on ? L.selbg : plain ? L.selbg : down ? L.dsp : L.pn2); g.fillRoundedRectangle(r, 4); }
        if (! plain) { g.setColour(on || hi || hasKeyboardFocus(true) ? L.selbd : L.ln); g.drawRoundedRectangle(r, 4, 1); }
        g.setColour(on || (plain && hi) ? L.ttl : L.tx.withAlpha(isEnabled() ? 1.f : .4f)); g.setFont(plain ? fSemi(h) : fBold(h));
        g.drawText(plain ? text : text.toUpperCase(), getLocalBounds().reduced(leftAligned ? 8 : 1, 0), leftAligned ? juce::Justification::centredLeft : juce::Justification::centred, false);
    }
};

/** Hover information that any component can carry. */
struct Tipped : juce::Component, juce::SettableTooltipClient {};

struct Fmt { std::function<String(float)> show; std::function<float(const String&)> read; };

/** Base of knob and fader: drag, Shift for fine, wheel, arrows, double click to reset, one host gesture per move. */
class ValueCtl : public Tipped
{
public:
    ValueCtl(Ui& u, juce::RangedAudioParameter& p, const String& label, const String& tip, Fmt f)
        : ui(u), param(p), name(label), fmt(std::move(f)), at(p, [this](float v) { val = v; repaint(); })
    { setTooltip(tip); setTitle(label); setWantsKeyboardFocus(true); at.sendInitialUpdate(); setMouseCursor(juce::MouseCursor::UpDownResizeCursor); }
    float norm() const { return param.convertTo0to1(val); }
    void setNorm(float n) { at.setValueAsPartOfGesture(param.convertFrom0to1(juce::jlimit(0.f, 1.f, n))); }
    void nudge(float d) { at.beginGesture(); setNorm(norm() + d); at.endGesture(); }
    void mouseDown(const juce::MouseEvent& e) override { if (! isEnabled() || e.mods.isPopupMenu()) return; grabKeyboardFocus(); last = e.position; acc = norm(); at.beginGesture(); dragging = true; press(e); }
    void mouseDrag(const juce::MouseEvent& e) override { if (dragging) { move(e); last = e.position; } }
    void mouseUp(const juce::MouseEvent&) override { if (dragging) { at.endGesture(); dragging = false; } }
    void mouseDoubleClick(const juce::MouseEvent&) override { if (isEnabled()) at.setValueAsCompleteGesture(param.convertFrom0to1(param.getDefaultValue())); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (isEnabled() && ! dragging && w.deltaY != 0) nudge((w.deltaY > 0 ? 1.f : -1.f) * (e.mods.isShiftDown() ? .004f : .02f)); }
    bool keyPressed(const juce::KeyPress& k) override
    {
        const float s = k.getModifiers().isShiftDown() ? .005f : .02f; const int c = k.getKeyCode();
        if (c == juce::KeyPress::upKey || c == juce::KeyPress::rightKey) { nudge(s); return true; } if (c == juce::KeyPress::downKey || c == juce::KeyPress::leftKey) { nudge(-s); return true; } return false;
    }
    void focusGained(FocusChangeType) override { repaint(); } void focusLost(FocusChangeType) override { repaint(); } void enablementChanged() override { repaint(); }
    String shown() const { return fmt.show(val); }
    std::function<void()> onMenu;
protected:
    virtual void press(const juce::MouseEvent&) {}
    virtual void move(const juce::MouseEvent& e) { acc += (last.y - e.position.y) / (e.mods.isShiftDown() ? 700.f : 170.f); acc = juce::jlimit(0.f, 1.f, acc); setNorm(acc); }
    Ui& ui; juce::RangedAudioParameter& param; String name; Fmt fmt; float val = 0, acc = 0; juce::Point<float> last; bool dragging = false; juce::ParameterAttachment at;
};
class Knob : public ValueCtl
{
public:
    using ValueCtl::ValueCtl; static constexpr int W = 66, H = 84;
    bool bipolar = false;
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); if (! isEnabled()) g.setOpacity(.4f); const float al = isEnabled() ? 1.f : .4f; const juce::Point<float> c { getWidth() * .5f, 28 };
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f, t = norm(), a = a0 + (a1 - a0) * t;
        g.setColour(L.pn2.withMultipliedAlpha(al)); g.fillEllipse(c.x - 17, c.y - 17, 34, 34); g.setColour((hasKeyboardFocus(true) ? L.selbd : L.ln).withMultipliedAlpha(al)); g.drawEllipse(c.x - 17, c.y - 17, 34, 34, 1.5f);
        const juce::PathStrokeType st(4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); juce::Path p; p.addCentredArc(c.x, c.y, 23, 23, 0, a0, a1, true); g.setColour(L.ln.withMultipliedAlpha(al)); g.strokePath(p, st);
        const float from = bipolar ? (a0 + a1) * .5f : a0; if (std::abs(a - from) > .01f) { juce::Path v; v.addCentredArc(c.x, c.y, 23, 23, 0, juce::jmin(from, a), juce::jmax(from, a), true); g.setColour(L.knob.withMultipliedAlpha(al)); g.strokePath(v, st); }
        g.setColour(L.tx.withMultipliedAlpha(al)); g.drawLine({ c.getPointOnCircumference(6, a), c.getPointOnCircumference(14, a) }, 2.5f);
        g.setColour(L.val.withMultipliedAlpha(al)); g.setFont(fMono(11)); g.drawText(shown(), 0, 53, getWidth(), 14, juce::Justification::centred, false);
        g.setColour(L.cap.withMultipliedAlpha(al)); g.setFont(fBold(13, .06f)); g.drawFittedText(name.toUpperCase(), 1, 66, getWidth() - 2, 17, juce::Justification::centred, 1, .7f);
    }
};
/** A small knob for dense panels. */
class Mini : public ValueCtl
{
public:
    using ValueCtl::ValueCtl; static constexpr int W = 58, H = 63; bool bipolar = false;
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); const float al = isEnabled() ? 1.f : .4f; const juce::Point<float> c { getWidth() * .5f, 18 }; const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f, a = a0 + (a1 - a0) * norm(), from = bipolar ? (a0 + a1) * .5f : a0;
        g.setColour(L.pn2.withMultipliedAlpha(al)); g.fillEllipse(c.x - 10, c.y - 10, 20, 20); g.setColour((hasKeyboardFocus(true) ? L.selbd : L.ln).withMultipliedAlpha(al)); g.drawEllipse(c.x - 10, c.y - 10, 20, 20, 1.2f);
        const juce::PathStrokeType st(3, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); juce::Path p; p.addCentredArc(c.x, c.y, 14, 14, 0, a0, a1, true); g.setColour(L.ln.withMultipliedAlpha(al)); g.strokePath(p, st);
        if (std::abs(a - from) > .01f) { juce::Path v; v.addCentredArc(c.x, c.y, 14, 14, 0, juce::jmin(from, a), juce::jmax(from, a), true); g.setColour(L.knob.withMultipliedAlpha(al)); g.strokePath(v, st); }
        g.setColour(L.tx.withMultipliedAlpha(al)); g.drawLine({ c.getPointOnCircumference(2, a), c.getPointOnCircumference(9, a) }, 2.f);
        g.setColour(L.val.withMultipliedAlpha(al)); g.setFont(fMono(10)); g.drawText(shown(), 0, 35, getWidth(), 13, juce::Justification::centred, false); g.setColour(L.tx.withMultipliedAlpha(.72f * al)); g.setFont(fSemi(11, .03f)); g.drawText(name.toUpperCase(), 0, 48, getWidth(), 14, juce::Justification::centred, false);
    }
};
class Fader : public ValueCtl
{
public:
    Fader(Ui& u, juce::RangedAudioParameter& p, const String& label, const String& tip, Fmt f) : ValueCtl(u, p, label, tip, std::move(f)) { setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); }
    RF track() const { return { 58.f, getHeight() * .5f - 4, getWidth() - 58.f - 66.f, 8 }; }
    void press(const juce::MouseEvent& e) override { if (! e.mods.isShiftDown()) { acc = juce::jlimit(0.f, 1.f, (e.position.x - track().getX()) / track().getWidth()); setNorm(acc); } }
    void move(const juce::MouseEvent& e) override { acc = juce::jlimit(0.f, 1.f, acc + (e.position.x - last.x) / track().getWidth() * (e.mods.isShiftDown() ? .2f : 1.f)); setNorm(acc); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); const auto t = track(); const float x = t.getX() + t.getWidth() * norm();
        g.setColour(L.cap); g.setFont(fBold(13)); g.drawText(name.toUpperCase(), 0, 0, 58, getHeight(), juce::Justification::centredLeft, false);
        g.setColour(L.dsp); g.fillRoundedRectangle(t, 4); g.setColour(L.acc.withAlpha(.85f)); g.fillRoundedRectangle(t.withRight(juce::jmax(t.getX() + 4, x)), 4); g.setColour(hasKeyboardFocus(true) ? L.selbd : L.ln); g.drawRoundedRectangle(t, 4, 1);
        g.setColour(L.tx); g.fillRoundedRectangle(x - 6, t.getCentreY() - 9, 12, 18, 3); g.setColour(juce::Colours::black); g.drawRoundedRectangle(x - 6, t.getCentreY() - 9, 12, 18, 3, 1);
        g.setColour(L.val); g.setFont(fMono(11)); g.drawText(shown(), getWidth() - 64, 0, 64, getHeight(), juce::Justification::centredRight, false);
    }
};
/** A row of buttons for one choice parameter, with its title above. */
class Seg : public Tipped
{
public:
    Seg(Ui& u, juce::RangedAudioParameter& p, const String& title, const juce::StringArray& names, const String& tip, int minW = 42)
        : ui(u), label(title), at(p, [this](float v) { for (int i = 0; i < b.size(); ++i) b[i]->setToggleState(i == juce::roundToInt(v), juce::dontSendNotification); })
    {
        setTooltip(tip); setTitle(title); for (int i = 0; i < names.size(); ++i) { auto* k = b.add(new Btn(u, names[i], tip)); addAndMakeVisible(k); k->onClick = [this, i] { at.setValueAsCompleteGesture((float) i); }; w.add(juce::jmax(minW, k->fit(5))); }
        at.sendInitialUpdate();
    }
    int width() const { int s = 0; for (int v : w) s += v + 2; return s - 2; } static constexpr int H = 38;
    void resized() override { int x = 0; for (int i = 0; i < b.size(); ++i) { b[i]->setBounds(x, 16, w[i], 22); x += w[i] + 2; } }
    void paint(Graphics& g) override { g.setColour(ui.L().cap); g.setFont(fBold(12, .06f)); g.drawText(label.toUpperCase(), 0, 0, getWidth(), 15, juce::Justification::centredLeft, false); }
private:
    Ui& ui; String label; juce::OwnedArray<Btn> b; juce::Array<int> w; juce::ParameterAttachment at;
};
class Toggle : public Btn
{
public:
    Toggle(Ui& u, juce::RangedAudioParameter& p, const String& t, const String& tip) : Btn(u, t, tip), at(p, [this](float v) { setToggleState(v > .5f, juce::dontSendNotification); }) { onClick = [this] { at.setValueAsCompleteGesture(getToggleState() ? 0.f : 1.f); }; at.sendInitialUpdate(); }
private:
    juce::ParameterAttachment at;
};

/** Info bubbles, look of text fields and dropdowns. */
class KitLaf : public juce::LookAndFeel_V4
{
public:
    explicit KitLaf(Ui& u) : ui(u) { refresh(); }
    void refresh()
    {
        const auto& L = ui.L(); using TE = juce::TextEditor;
        setColour(TE::backgroundColourId, L.dsp); setColour(TE::textColourId, L.tx); setColour(TE::outlineColourId, L.ln); setColour(TE::focusedOutlineColourId, L.selbd); setColour(TE::highlightColourId, L.acc.withAlpha(.5f)); setColour(TE::highlightedTextColourId, L.tx); setColour(juce::CaretComponent::caretColourId, L.val);
    }
    static juce::TextLayout tipLayout(const String& t, Colour c, float w) { juce::AttributedString s; s.append(t, fMed(13), c); s.setLineSpacing(1); juce::TextLayout l; l.createLayoutWithBalancedLineLengths(s, w); return l; }
    RI getTooltipBounds(const String& t, juce::Point<int> p, RI area) override
    {
        const auto l = tipLayout(t, juce::Colours::white, 250); const int w = (int) std::ceil(l.getWidth()) + 18, h = (int) std::ceil(l.getHeight()) + 14;
        return RI(p.x + (p.x > area.getCentreX() ? -(w + 10) : 14), p.y + (p.y > area.getCentreY() ? -(h + 8) : 16), w, h).constrainedWithin(area.reduced(6));
    }
    void drawTooltip(Graphics& g, const String& t, int w, int h) override
    {
        const RF r { 0, 0, (float) w, (float) h }; g.setColour(Colour(0xff0b0b10)); g.fillRoundedRectangle(r, 5); g.setColour(ui.L().selbd); g.drawRoundedRectangle(r.reduced(.5f), 5, 1); tipLayout(t, ui.L().tx, (float) w - 16).draw(g, r.reduced(9, 7));
    }
private:
    Ui& ui;
};
/** Bubbles after a second of rest, inside the window (so they scale with it) and only while they are switched on. */
class Bubbles : public juce::TooltipWindow
{
public:
    Bubbles(juce::Component* parent, Ui& u) : juce::TooltipWindow(parent, 1000), ui(u) { setOpaque(false); }
    String getTipFor(juce::Component& c) override { return ui.tips ? juce::TooltipWindow::getTipFor(c) : String(); }
private:
    Ui& ui;
};

/** Panel over the window: title, lines, own controls, buttons. Click outside or Escape closes it. */
class Dialog : public juce::Component
{
public:
    struct Action { String text; bool main = false; std::function<bool()> run; };      // run returns false to keep it open
    Dialog(Ui& u, String titleText) : ui(u), title(std::move(titleText)) { setWantsKeyboardFocus(true); }
    void line(const String& t) { items.push_back({ t, false, nullptr, 0 }); }
    void bullet(const String& t) { items.push_back({ t, true, nullptr, 0 }); }
    template <class T> T* add(T* c, int h) { own.add(c); addAndMakeVisible(c); items.push_back({ {}, false, c, h }); return c; }
    Btn* row(const String& t, const String& button, bool on = false) { auto* b = new Btn(ui, button); b->setToggleState(on, juce::dontSendNotification); own.add(b); addAndMakeVisible(b); items.push_back({ t, false, b, -24 }); return b; }
    void action(const String& t, bool main = false, std::function<bool()> f = {}) { auto* b = new Btn(ui, t); own.add(b); acts.add(b); b->setToggleState(main, juce::dontSendNotification); addAndMakeVisible(b); b->onClick = [this, f] { juce::Component::SafePointer<Dialog> s(this); if (! f || f()) if (s) s->close(); }; if (main) enter = b; }
    void open(juce::Component& parent, int w = 560) { width = w; parent.addAndMakeVisible(this); setBounds(parent.getLocalBounds()); layout(); if (! focusFirst()) grabKeyboardFocus(); }
    void close() { if (auto* p = getParentComponent()) { p->removeChildComponent(this); } juce::MessageManager::callAsync([s = juce::Component::SafePointer<Dialog>(this)] { delete s.getComponent(); }); }
    void relayout() { layout(); repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { if (! box.contains(e.position.toInt())) close(); }
    bool keyPressed(const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { close(); return true; } if (k == juce::KeyPress::returnKey && enter) { enter->triggerClick(); return true; } return false; }
    void resized() override { if (width) layout(); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); g.fillAll(juce::Colours::black.withAlpha(.72f)); const auto r = box.toFloat(); g.setColour(L.pn); g.fillRoundedRectangle(r, 8); g.setColour(L.selbd); g.drawRoundedRectangle(r.reduced(.5f), 8, 1);
        g.setColour(L.ttl); g.setFont(fBold(18, .06f)); g.drawText(title.toUpperCase(), box.getX() + 16, box.getY() + 12, box.getWidth() - 32, 24, juce::Justification::centredLeft, false);
        for (auto& i : items)
        {
            if (i.text.isEmpty()) continue; g.setColour(L.tx);
            if (i.h < 0) { g.setFont(fSemi(14)); g.drawText(i.text, i.r, juce::Justification::centredLeft, false); continue; }
            if (i.bullet) { g.setColour(L.cap); g.fillEllipse((float) i.r.getX() + 3, (float) i.r.getY() + 7, 4, 4); }
            layoutText(i.text, L.tx, (float) i.r.getWidth() - (i.bullet ? 16 : 0)).draw(g, i.r.toFloat().withTrimmedLeft(i.bullet ? 16.f : 0.f));
        }
    }
    Ui& ui;
private:
    struct Item { String text; bool bullet; juce::Component* c; int h; RI r {}; };
    static juce::TextLayout layoutText(const String& t, Colour c, float w) { juce::AttributedString s; s.append(t, fMed(14), c); juce::TextLayout l; l.createLayout(s, w); return l; }
    bool focusFirst() { for (auto* c : own) if (dynamic_cast<juce::TextEditor*>(c)) { c->grabKeyboardFocus(); return true; } return false; }
    void layout()
    {
        const int in = width - 32; int h = 46; for (auto& i : items) h += (i.h < 0 ? -i.h : i.c ? i.h : (int) std::ceil(layoutText(i.text, juce::Colours::white, (float) in - (i.bullet ? 16 : 0)).getHeight())) + 7; h += 44;
        box = RI(width, h).withCentre(getLocalBounds().getCentre()); int y = box.getY() + 46; const int x = box.getX() + 16;
        for (auto& i : items)
        {
            const int ih = i.h < 0 ? -i.h : i.c ? i.h : (int) std::ceil(layoutText(i.text, juce::Colours::white, (float) in - (i.bullet ? 16 : 0)).getHeight()); i.r = { x, y, in, ih };
            if (i.c) { if (i.h < 0) { auto* b = static_cast<Btn*>(i.c); const int bw = juce::jmax(60, b->fit(12)); b->setBounds(x + in - bw, y, bw, ih); } else i.c->setBounds(i.r); } y += ih + 7;
        }
        int bx = box.getRight() - 16; for (int k = acts.size(); --k >= 0;) { const int bw = juce::jmax(64, acts[k]->fit(12)); bx -= bw; acts[k]->setBounds(bx, box.getBottom() - 38, bw, 26); bx -= 6; }
    }
    String title; std::vector<Item> items; juce::OwnedArray<juce::Component> own; juce::Array<Btn*> acts; Btn* enter = nullptr; RI box; int width = 0;
};
/** Drop-down list inside the window, in columns when it is long (no scroll bars). */
class Menu : public juce::Component
{
public:
    Menu(Ui& u) : ui(u) {}
    void head(const String& t) { rows.push_back({ t, nullptr }); }
    void item(const String& t, bool on, std::function<void()> f) { auto* b = new Btn(ui, t); b->plain = b->leftAligned = true; b->h = 14; b->setToggleState(on, juce::dontSendNotification); btns.add(b); addAndMakeVisible(b); b->onClick = [this, f] { auto g = f; close(); if (g) g(); }; rows.push_back({ {}, b }); }
    void open(juce::Component& parent, RI under, int colW = 190)
    {
        parent.addAndMakeVisible(this); setBounds(parent.getLocalBounds()); const int maxRows = (getHeight() - under.getBottom() - 24) / 24, n = (int) rows.size(), cols = (n + maxRows - 1) / juce::jmax(1, maxRows), per = juce::jmin(maxRows, n);
        const int w = juce::jmax(colW, under.getWidth()) * cols + 6; box = { juce::jlimit(28, juce::jmax(28, getWidth() - 28 - w), under.getX()), under.getBottom() + 3, w, per * 24 + 6 };
        for (int i = 0; i < n; ++i) { rows[(size_t) i].r = { box.getX() + 3 + (i / per) * ((w - 6) / cols), box.getY() + 3 + (i % per) * 24, (w - 6) / cols, 23 }; if (rows[(size_t) i].b) rows[(size_t) i].b->setBounds(rows[(size_t) i].r); }
        setWantsKeyboardFocus(true); grabKeyboardFocus();
    }
    void close() { if (auto* p = getParentComponent()) p->removeChildComponent(this); juce::MessageManager::callAsync([s = juce::Component::SafePointer<Menu>(this)] { delete s.getComponent(); }); }
    void mouseDown(const juce::MouseEvent&) override { close(); }
    bool keyPressed(const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { close(); return true; } return false; }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); const auto r = box.toFloat(); g.setColour(juce::Colours::black.withAlpha(.4f)); g.fillRoundedRectangle(r.translated(0, 4).expanded(3), 8); g.setColour(L.pn); g.fillRoundedRectangle(r, 6); g.setColour(L.selbd); g.drawRoundedRectangle(r.reduced(.5f), 6, 1);
        g.setColour(L.cap); g.setFont(fBold(11, .1f)); for (auto& i : rows) if (! i.b) g.drawText(i.t.toUpperCase(), i.r.reduced(8, 0), juce::Justification::centredLeft, false);
    }
private:
    struct Row { String t; Btn* b; RI r {}; }; Ui& ui; std::vector<Row> rows; juce::OwnedArray<Btn> btns; RI box;
};

/** A choice parameter as a dropdown. */
class Drop : public Btn
{
public:
    Drop(Ui& u, juce::RangedAudioParameter& p, juce::Component& windowIn, const juce::StringArray& n, const String& title, const String& tip) : Btn(u, title, tip), window(windowIn), names(n), at(p, [this](float v) { cur = juce::jlimit(0, names.size() - 1, juce::roundToInt(v)); text = names[cur]; repaint(); }) { at.sendInitialUpdate(); h = 11; onClick = [this] { auto* m = new Menu(ui); for (int i = 0; i < names.size(); ++i) m->item(names[i], i == cur, [this, i] { at.setValueAsCompleteGesture((float) i); }); m->open(window, window.getLocalArea(this, getLocalBounds()), 110); }; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY != 0) { const int to = juce::jlimit(0, names.size() - 1, cur + (w.deltaY > 0 ? 1 : -1)); if (to != cur) at.setValueAsCompleteGesture((float) to); } }
    void paintButton(Graphics& g, bool hi, bool) override
    {
        const auto& L = ui.L(); const auto r = getLocalBounds().toFloat().reduced(.5f); g.setColour(L.pn2); g.fillRoundedRectangle(r, 4); g.setColour(hi || hasKeyboardFocus(true) ? L.selbd : L.selbd.withAlpha(.55f)); g.drawRoundedRectangle(r, 4, 1);
        g.setColour(L.ttl); g.setFont(fSemi(h)); g.drawText(text, getLocalBounds().withTrimmedLeft(5).withTrimmedRight(11), juce::Justification::centredLeft, false); juce::Path t; const float x = r.getRight() - 6.5f, y = r.getCentreY(); t.addTriangle(x - 3, y - 1.5f, x + 3, y - 1.5f, x, y + 2.5f); g.fillPath(t);
    }
    int cur = 0;
private:
    juce::Component& window; juce::StringArray names; juce::ParameterAttachment at;
};

/** Factory and own presets. Own ones are small JSON files the user can copy, in <settings>/Studio 87/<product>/presets. */
class Presets
{
public:
    struct P { String name; std::map<String, float> v; bool user = false; juce::File file {}; juce::var extra {}; };
    std::function<juce::var()> getExtra; std::function<void(const juce::var&)> setExtra;      // what does not fit in a parameter (a drawn line, a sound choice); setExtra must check what it gets
    Presets(juce::AudioProcessorValueTreeState& s, String product, juce::StringArray keys, std::vector<P> factory) : st(s), prod(std::move(product)), ids(std::move(keys)), fact(std::move(factory)) { rescan(); }
    static juce::File root(const String& product) { return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Studio 87").getChildFile(product); }
    juce::File dir() const { return root(prod).getChildFile("presets"); }
    void rescan()
    {
        const auto keep = current(); list = fact; auto files = dir().findChildFiles(juce::File::findFiles, false, "*.json"); files.sort();
        for (auto& f : files) if (f.getSize() < 65536) { P p; if (parse(f.loadFileAsString(), p)) { p.user = true; p.file = f; p.name = f.getFileNameWithoutExtension(); list.push_back(p); } }
        select(keep);
    }
    String current() const { return st.state.getProperty("preset", list.empty() ? String() : list[0].name).toString(); }
    int index() const { const auto n = current(); const bool u = (bool) st.state.getProperty("presetUser", false); for (size_t i = 0; i < list.size(); ++i) if (list[i].name == n && list[i].user == u) return (int) i; return -1; }
    bool modified() const { const int i = index(); if (i < 0) return true; if (getExtra && ! list[(size_t) i].extra.isVoid() && juce::JSON::toString(getExtra(), true) != juce::JSON::toString(list[(size_t) i].extra, true)) return true; for (auto& [k, v] : list[(size_t) i].v) { auto* p = st.getParameter(k); if (p && std::abs(p->getNormalisableRange().convertFrom0to1(p->getValue()) - v) > 1e-3f * juce::jmax(1.f, std::abs(v))) return true; } return false; }
    void load(int i)
    {
        if (list.empty()) return; const int n = (int) list.size(); i = ((i % n) + n) % n; const auto p = list[(size_t) i];
        for (auto& k : ids) if (auto* q = st.getParameter(k)) { const auto it = p.v.find(k); const float to = it != p.v.end() ? q->getNormalisableRange().convertTo0to1(q->getNormalisableRange().snapToLegalValue(it->second)) : q->getDefaultValue(); if (q->getValue() != to) { q->beginChangeGesture(); q->setValueNotifyingHost(to); q->endChangeGesture(); } }
        if (setExtra) setExtra(p.extra); setCurrent(p.name, p.user);
    }
    void step(int d) { const int i = index(); load(i < 0 ? 0 : i + d); }
    std::map<String, float> snapshot() const { std::map<String, float> m; for (auto& k : ids) if (auto* q = st.getParameter(k)) m[k] = q->getNormalisableRange().convertFrom0to1(q->getValue()); return m; }
    static String clean(const String& s) { return juce::File::createLegalFileName(s.trim()).substring(0, 40).trim(); }
    bool exists(const String& n) const { for (auto& p : list) if (p.user && p.name.equalsIgnoreCase(n)) return true; return false; }
    bool save(const String& n) { const auto c = clean(n); if (c.isEmpty() || ! dir().createDirectory() || ! dir().getChildFile(c + ".json").replaceWithText(text(c), false, false, "\n")) return false; setCurrent(c, true); rescan(); return true; }
    bool rename(const String& n) { const int i = index(); const auto c = clean(n); if (c.isEmpty()) return false; if (i < 0 || ! list[(size_t) i].user) return save(c); const auto f = list[(size_t) i].file; if (! f.moveFileTo(dir().getChildFile(c + ".json"))) return false; setCurrent(c, true); rescan(); return true; }
    void removeCurrent() { const int i = index(); if (i >= 0 && list[(size_t) i].user) { list[(size_t) i].file.deleteFile(); rescan(); load(0); } }
    String text(const String& n) const { auto* o = new juce::DynamicObject(); auto* v = new juce::DynamicObject(); for (auto& [k, x] : snapshot()) v->setProperty(k, std::round(x * 1000.) / 1000.); o->setProperty("studio87", "preset"); o->setProperty("product", prod); o->setProperty("name", n); o->setProperty("params", juce::var(v)); if (getExtra) o->setProperty("extra", getExtra()); return juce::JSON::toString(juce::var(o)); }
    bool parse(const String& t, P& out) const
    {
        const auto j = juce::JSON::parse(t); auto* o = j["params"].getDynamicObject(); if (! o) return false; int n = 0; out.name = clean(j["name"].toString()); out.extra = j["extra"];
        for (auto& k : ids) if (auto* q = st.getParameter(k)) if (o->hasProperty(k)) { const auto q0 = o->getProperty(k); const double x = q0; if ((q0.isDouble() || q0.isInt() || q0.isInt64()) && std::isfinite(x)) { out.v[k] = q->getNormalisableRange().snapToLegalValue(q->getNormalisableRange().getRange().clipValue((float) x)); ++n; } } return n > 0;
    }
    bool importText(const String& t) { P p; if (! parse(t, p)) return false; for (auto& [k, v] : p.v) if (auto* q = st.getParameter(k)) q->setValueNotifyingHost(q->getNormalisableRange().convertTo0to1(v)); if (setExtra) setExtra(p.extra); String n = p.name.isEmpty() ? String("Imported") : p.name; for (int i = 2; exists(n); ++i) n = p.name + " " + String(i); return save(n); }
    const std::vector<P>& all() const { return list; }
private:
    void setCurrent(const String& n, bool u) { st.state.setProperty("preset", n, nullptr); st.state.setProperty("presetUser", u, nullptr); }
    void select(const String&) {}
    juce::AudioProcessorValueTreeState& st; String prod; juce::StringArray ids; std::vector<P> fact, list;
};
}
